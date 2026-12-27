// PluginInfo.h
#pragma once

namespace plugininfo
{
inline constexpr const char* name   = "TWD DLX III";
inline constexpr const char* vendor = "Helmut Keller Audio";
inline constexpr const char* pluginId = "Twd3";          // = PLUGIN_CODE in CMakeLists.txt; start of the screenshot file names
inline constexpr const char* website = "https://www.helmutkelleraudio.de/";

#ifdef JucePlugin_VersionString
inline constexpr const char* version = JucePlugin_VersionString;     // from project(... VERSION ...) in CMakeLists.txt
#else
inline constexpr const char* version = "dev";
#endif
}
