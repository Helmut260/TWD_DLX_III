#pragma once

#include <juce_core/juce_core.h>

/** Number <-> text rules shared by the parameter texts (host) and the GUI:

    Display:  |value| >= 1000 is shown as value / 1000, a blank and "k"; a unit is attached directly to the k
              ("1.25 kHz", "2 k"). Below 1000 the unit follows the number after a blank ("630 Hz", "12.5 dB", "50 %").
    Input:    a "k" anywhere in the text multiplies the typed number by 1000 ("2k", "1,25 kHz"); the decimal
              comma is accepted; any other text (the unit) is ignored.                                          */
namespace numtext
{
    /** "12.50000" -> "12.5", "630.000" -> "630" */
    inline juce::String trimmed (double value, int decimals)
    {
        auto s = juce::String (value, decimals);

        if (s.containsChar ('.'))
        {
            s = s.trimCharactersAtEnd ("0");
            if (s.endsWithChar ('.'))
                s = s.dropLastCharacters (1);
        }

        return s == "-0" ? juce::String ("0") : s;
    }

    /** `unit` without leading blank, may be empty */
    inline juce::String format (double value, int decimals, const juce::String& unit)
    {
        if (std::abs (value) >= 1000.0)
            return trimmed (value / 1000.0, decimals) + " k" + unit;

        return trimmed (value, decimals) + (unit.isEmpty() ? juce::String() : " " + unit);
    }

    /** false if the text has no digit */
    inline bool parse (const juce::String& text, double& value)
    {
        const auto t = text.trim().replaceCharacter (',', '.');
        const auto digits = t.retainCharacters ("+-.0123456789");

        if (! digits.containsAnyOf ("0123456789"))
            return false;

        value = digits.getDoubleValue();

        if (t.containsIgnoreCase ("k"))
            value *= 1000.0;

        return true;
    }
}
