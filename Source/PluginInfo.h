// PluginInfo.h
#pragma once

namespace plugininfo
{
inline constexpr const char* name   = "TWD DLX III";
inline constexpr const char* vendor = "Helmut Keller Audio";

#ifdef JucePlugin_VersionString
inline constexpr const char* version = JucePlugin_VersionString;     // from project(... VERSION ...) in CMakeLists.txt
#else
inline constexpr const char* version = "dev";
#endif
}
