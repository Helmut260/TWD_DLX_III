// HkAdnl.h
// C++ port of HK_LIB_ADNL: nonlinearity with first order antiderivative antialiasing.
// The nonlinearity is a generalized logistic function (GLF), optionally with a
// negative feedback loop ("closed loop"), stored as a table of cubic polynomials
// and their antiderivatives.
// Original JSFX library by Helmut Keller.
//
// Float implementation notes
//  * The table is built in double (it contains a cumulative integral and 1/dx^3 terms) and
//    rounded to float afterwards.
//  * The antiderivative is re-centred so that it is zero at x = 0 (the bias point). The
//    antialiasing evaluates (z1 - z0) / (x1 - x0), which is independent of an additive
//    constant, but with float it matters: around the operating point z is then small, so
//    the subtraction keeps its precision also for quiet signals.
//  * Table rows are padded to 64 bytes (one cache line per lookup).
#pragma once

#include "HkCommon.h"
#include <cstddef>
#include <new>
#include <vector>

namespace hk
{
class Adnl
{
public:
    static constexpr double xmax = 15.0;                    // table range: -xmax .. xmax
    static constexpr double dx   = 0.02;                    // table resolution
    static constexpr int    rows = (int) (2.0 * xmax / dx + 0.5);               // 1500 rows
    static constexpr int    zeroRow = rows / 2;                                 // row that starts at x = 0
    static constexpr int    stride = 16;                                        // floats per row (64 bytes)
    static constexpr int    glfPoints = (int) (2.0 * xmax / (dx / 3.0) + 0.5) + 1 + 16;
    static constexpr int    tableOffset = 3 * glfPoints;                        // start of the temp table
    /** size (in doubles) of the shared scratch buffer needed by setGlf() */
    static constexpr int    auxSize = tableOffset + rows * 9;

    Adnl() = default;
    Adnl (const Adnl&) = delete;
    Adnl& operator= (const Adnl&) = delete;
    ~Adnl() { release(); }

    /** scratch: shared temporary buffer of at least auxSize doubles (so that no memory
        is allocated while the table is rebuilt on the audio thread) */
    void init (std::vector<double>* scratch)
    {
        aux = scratch;

        if (table == nullptr)
            table = static_cast<float*> (::operator new ((size_t) rows * stride * sizeof (float), std::align_val_t (64)));

        std::fill (table, table + (size_t) rows * stride, 0.0f);
        x0 = y0 = z0 = 0.0f;
        ymin = ymax = zLeft = 0.0f;
    }

    /** k0: position of bias, b: curve parameter, type: 0 = A, 1 = B (blend in between),
        kloop: open loop gain (0 = open loop) */
    void setGlf (double k0, double b, double type, double kloop)
    {
        auto& a = *aux;

        const double va  = std::log (k0) / std::log (1.0 + std::exp (b));
        const double kaa = -1.0 / va * std::pow (1.0 + std::exp (b), 1.0 - va) / std::exp (b);

        const double vb  = std::log (1.0 - k0) / std::log (1.0 + std::exp (-b));
        const double kab = -1.0 / vb * std::pow (1.0 + std::exp (-b), 1.0 - vb) / std::exp (-b);

        const double dx1 = dx / 3.0;
        const int lastIdx = (int) std::floor (18.0 * xmax / dx + 0.5);   // index of the point at +xmax

        // 1) GLF (and warped input for closed loop) at points spaced dx/3
        int ak = 0;
        double xth = -xmax;

        while (xth < xmax + 0.5 * dx1 && ak + 2 < tableOffset)
        {
            a[(size_t) ak] = (1.0 - type) * (std::pow (1.0 + std::exp (b - kaa * xth), va) - k0);
            a[(size_t) ak] += type * (1.0 - std::pow (1.0 + std::exp (-b + kab * xth), vb) - k0);

            if (kloop > 0.0)
                a[(size_t) ak + 1] = (xth + kloop * a[(size_t) ak]) / (kloop + 1.0);

            ak += 3;
            xth += dx1;
        }

        // 2) closed loop: resample the closed loop transfer function onto the regular grid
        if (kloop > 0.0)
        {
            xth = -xmax;
            const double xxmin = a[1];
            const double xxmax = a[(size_t) lastIdx + 1];
            ak = 0;
            int ab = 0;

            while (xth < xmax + 0.5 * dx1 && ab + 2 < tableOffset)
            {
                if (xxmin > xth)
                {
                    a[(size_t) ab + 2] = -k0;
                }
                else if (xxmax < xth)
                {
                    a[(size_t) ab + 2] = 1.0 - k0;
                }
                else
                {
                    while (ak < lastIdx && a[(size_t) ak + 1] <= xth)
                        ak += 3;

                    ak -= 3;
                    double dy = a[(size_t) ak + 3] - a[(size_t) ak];
                    dy = dy * (xth - a[(size_t) ak + 1]);
                    dy = dy / (a[(size_t) ak + 4] - a[(size_t) ak + 1]);
                    a[(size_t) ab + 2] = a[(size_t) ak] + dy;
                }

                ab += 3;
                xth += dx1;
            }
        }

        // 3) polynomial coefficients of the function and of its antiderivative per row (double)
        double* tmp = a.data() + tableOffset;
        xth = -xmax;
        double b00 = 0.0, b10 = 0.0, b20 = 0.0, b30 = 0.0, b40 = 0.0;
        double f0 = -k0;
        int row = 0;
        ak = 0;

        while (xth < xmax - 0.5 * dx && row < rows)
        {
            double f1, f2, f3;

            if (kloop > 0.0)
            {
                f1 = a[(size_t) ak + 5];
                f2 = a[(size_t) ak + 8];
                f3 = a[(size_t) ak + 11];
            }
            else
            {
                f1 = a[(size_t) ak + 3];
                f2 = a[(size_t) ak + 6];
                f3 = a[(size_t) ak + 9];
            }

            const double a0 = f0;
            f0 = f3;

            f1 -= a0;
            f2 -= a0;
            f3 -= a0;

            const double a1 = (f3 - 4.5 * f2 + 9.0 * f1) / dx;
            const double a2 = (-4.5 * f3 + 18.0 * f2 - 22.5 * f1) / std::pow (dx, 2.0);
            const double a3 = (4.5 * f3 - 13.5 * f2 + 13.5 * f1) / std::pow (dx, 3.0);

            const double b0 = b00 + dx * (b10 + dx * (b20 + dx * (b30 + dx * b40)));
            const double b1 = a0;
            const double b2 = a1 / 2.0;
            const double b3 = a2 / 3.0;
            const double b4 = a3 / 4.0;

            double* t = tmp + (size_t) row * 9;
            t[0] = a3; t[1] = a2; t[2] = a1; t[3] = a0;
            t[4] = b4; t[5] = b3; t[6] = b2; t[7] = b1; t[8] = b0;

            ++row;
            ak += 9;
            xth += dx;

            b00 = b0; b10 = b1; b20 = b2; b30 = b3; b40 = b4;
        }

        // 4) round to float, re-centre the antiderivative at x = 0
        const double zc = tmp[(size_t) zeroRow * 9 + 8];

        for (int r = 0; r < rows; ++r)
        {
            const double* s = tmp + (size_t) r * 9;
            float* d = table + (size_t) r * stride;

            for (int i = 0; i < 8; ++i)
                d[i] = (float) s[i];

            d[8] = (float) (s[8] - zc);

            for (int i = 9; i < stride; ++i)
                d[i] = 0.0f;
        }

        ymin  = (float) -k0;
        ymax  = (float) (1.0 - k0);
        zLeft = (float) -zc;                    // antiderivative at x = -xmax

        // state at x = 0
        x0 = 0.0f;
        y0 = table[(size_t) zeroRow * stride + 3];
        z0 = table[(size_t) zeroRow * stride + 8];
    }

    HK_FORCEINLINE float process (float x) noexcept
    {
        constexpr float xmaxF = (float) xmax;
        constexpr float dxF   = (float) dx;
        constexpr float invDx = (float) (1.0 / dx);

        float y1, z1;

        if (HK_UNLIKELY (x <= -xmaxF))
        {
            y1 = ymin;
            z1 = ymin * (x + xmaxF) + zLeft;
        }
        else if (HK_UNLIKELY (x >= xmaxF))
        {
            y1 = ymax;
            z1 = evalZ (table + (size_t) (rows - 1) * stride, dxF) + ymax * (x - xmaxF);
        }
        else
        {
            // index/offset relative to x = 0: keeps w accurate for small signals
            const float fi = std::floor (x * invDx);
            int index = (int) fi + zeroRow;
            index = std::min (std::max (index, 0), rows - 1);

            const float w = x - fi * dxF;
            const float* ab = table + (size_t) index * stride;
            const float w2 = w * w;

            // Estrin evaluation of the cubic (y) and of its quartic antiderivative (z)
            y1 = (ab[3] + ab[2] * w) + w2 * (ab[1] + ab[0] * w);
            z1 = (ab[8] + ab[7] * w) + w2 * ((ab[6] + ab[5] * w) + w2 * ab[4]);
        }

        const float dx0 = x - x0;
        const float sum = std::abs (x + x0);
        x0 = x;

        // First order antiderivative antialiasing: out = (z1 - z0) / dx0 = mean of y over the step.
        // For small steps the mean is computed from the average of the end values instead
        // (error dx0^2 * y'' / 12, i.e. below -100 dB for dx0 < 1e-3). This is not only a shortcut:
        // in single precision the rounding error of (z1 - z0) is about 1e-7 * |z|, and dividing it
        // by a tiny dx0 would turn it into noise (audible with silent or very quiet input, where
        // the input of the nonlinearity hovers around 0 with steps of 1e-9 or less).
        // The threshold grows with |x| because |z| (and its rounding error) does.
        float out;
        if (std::abs (dx0) < 0.001f + 0.0005f * sum)
            out = 0.5f * (y1 + y0);
        else
            out = (z1 - z0) / dx0;

        y0 = y1;
        z0 = z1;

        return out;
    }

    float ymin = 0.0f, ymax = 0.0f;

private:
    static HK_FORCEINLINE float evalZ (const float* ab, float w) noexcept
    {
        const float w2 = w * w;
        return (ab[8] + ab[7] * w) + w2 * ((ab[6] + ab[5] * w) + w2 * ab[4]);
    }

    void release() noexcept
    {
        if (table != nullptr)
            ::operator delete (table, std::align_val_t (64));
        table = nullptr;
    }

    float* table = nullptr;                 // rows * stride floats: a3 a2 a1 a0 b4 b3 b2 b1 b0 (+ padding)
    std::vector<double>* aux = nullptr;
    float x0 = 0.0f, y0 = 0.0f, z0 = 0.0f, zLeft = 0.0f;
};

} // namespace hk
