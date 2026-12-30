/*
**	Copyright 2026 İlyas Akın
**	Additional terms under GNU GPL section 7 apply: see LICENSE.md.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// installfallback.cpp: see installfallback.h.

#include "installfallback.h"

#include "zhio.h"

#include <stdio.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#include <stdlib.h>
#else
#include <strings.h>
#include <unistd.h>
#endif

#ifndef F_OK
#define F_OK 0
#endif

namespace {

std::string theRoot;

#if defined(_WIN32)
const char SEPARATOR = '\\';
#else
const char SEPARATOR = '/';
#endif

const char ZERO_HOUR_ARCHIVE[] = "INIZH.big";

// The Zero Hour folder's names on the installs players have (retail, First Decade, Steam, EA App), as
// PosixInstallRoot.cpp has them.
const char * const ZERO_HOUR_FOLDER_NAMES[] = {
	"Command & Conquer Generals - Zero Hour",
	"Command & Conquer Generals Zero Hour",
	"Command and Conquer Generals Zero Hour",
	"Command & Conquer(tm) Generals Zero Hour",
	"Zero Hour" };

bool exists(const std::string & path)
{
	return !path.empty() && zh_access(path.c_str(), F_OK) == 0;
}

bool same_folder(const std::string & a, const std::string & b)
{
#if defined(_WIN32)
	return _stricmp(a.c_str(), b.c_str()) == 0;
#else
	return a == b;
#endif
}

void add_once(std::vector<std::string> & list, const std::string & item)
{
	if (item.empty()) {
		return;
	}
	for (size_t i = 0; i < list.size(); ++i) {
		if (same_folder(list[i], item)) {
			return;
		}
	}
	list.push_back(item);
}

std::string argument_value(const std::vector<std::string> & arguments, const char * name)
{
	for (size_t i = 0; i + 1 < arguments.size(); ++i) {
#if defined(_WIN32)
		if (_stricmp(arguments[i].c_str(), name) == 0) {
#else
		if (strcasecmp(arguments[i].c_str(), name) == 0) {
#endif
			return arguments[i + 1];
		}
	}
	return std::string();
}

}  // namespace

void InstallFallback_Set_Root(const std::string & folder)
{
	theRoot = folder;
}

const std::string & InstallFallback_Root()
{
	return theRoot;
}

bool InstallFallback_Is_Relative(const char * path)
{
	if (path == NULL) {
		return false;
	}
	if (path[0] == '\\' || path[0] == '/') {
		return false;
	}
	// a drive: "C:\..." and "C:..." alike
	if (path[0] != 0 && path[1] == ':') {
		return false;
	}
	return true;
}

std::string InstallFallback_Join(const std::string & folder, const std::string & name)
{
	if (folder.empty()) {
		return name;
	}
	if (name.empty()) {
		return folder;
	}
	const char last = folder[folder.size() - 1];
	if (last == '\\' || last == '/') {
		return folder + name;
	}
	return folder + SEPARATOR + name;
}

std::string InstallFallback_Resolve(const char * path)
{
	if (path == NULL) {
		return std::string();
	}
	if (theRoot.empty() || path[0] == 0 || !InstallFallback_Is_Relative(path) || exists(path)) {
		return path;
	}
	const std::string under_root = InstallFallback_Join(theRoot, path);
	return exists(under_root) ? under_root : std::string(path);
}

bool InstallFallback_Is_Zero_Hour_Folder(const std::string & folder)
{
	return !folder.empty() && exists(InstallFallback_Join(folder, ZERO_HOUR_ARCHIVE));
}

std::vector<std::string> InstallFallback_Steam_Libraries(const std::string & steam_folder)
{
	std::vector<std::string> libraries;
	if (steam_folder.empty()) {
		return libraries;
	}
	add_once(libraries, steam_folder);

	const std::string vdf_path = InstallFallback_Join(InstallFallback_Join(steam_folder, "steamapps"), "libraryfolders.vdf");
	FILE * vdf = zh_fopen(vdf_path.c_str(), "rb");
	if (vdf == NULL) {
		return libraries;
	}
	char line[4096];
	while (fgets(line, sizeof(line), vdf) != NULL) {
		// "path"		"D:\\SteamLibrary", the value's backslashes escaped
		const char * key = strstr(line, "\"path\"");
		if (key == NULL) {
			continue;
		}
		const char * open = strchr(key + 6, '"');
		if (open == NULL) {
			continue;
		}
		std::string value;
		const char * c = open + 1;
		for (; *c != 0 && *c != '"'; ++c) {
			if (*c == '\\' && c[1] != 0) {
				++c;
			}
			value += *c;
		}
		if (*c == '"') {
			add_once(libraries, value);
		}
	}
	fclose(vdf);
	return libraries;
}

std::vector<std::string> InstallFallback_Known_Places(const std::vector<std::string> & registered,
	const std::vector<std::string> & steam_folders, const std::vector<std::string> & program_folders)
{
	const size_t names = sizeof(ZERO_HOUR_FOLDER_NAMES) / sizeof(ZERO_HOUR_FOLDER_NAMES[0]);
	std::vector<std::string> places;
	for (size_t i = 0; i < registered.size(); ++i) {
		add_once(places, registered[i]);
	}
	for (size_t s = 0; s < steam_folders.size(); ++s) {
		const std::vector<std::string> libraries = InstallFallback_Steam_Libraries(steam_folders[s]);
		for (size_t l = 0; l < libraries.size(); ++l) {
			const std::string common = InstallFallback_Join(InstallFallback_Join(libraries[l], "steamapps"), "common");
			for (size_t n = 0; n < names; ++n) {
				add_once(places, InstallFallback_Join(common, ZERO_HOUR_FOLDER_NAMES[n]));
			}
		}
	}
	for (size_t p = 0; p < program_folders.size(); ++p) {
		for (size_t n = 0; n < names; ++n) {
			add_once(places, InstallFallback_Join(program_folders[p], ZERO_HOUR_FOLDER_NAMES[n]));
		}
	}
	return places;
}

InstallFallbackChoice InstallFallback_Choose(const std::vector<std::string> & arguments,
	const std::string & executable_folder, const std::vector<std::string> & candidates)
{
	InstallFallbackChoice choice;
	choice.source = FALLBACK_NOT_FOUND;

	// 1. -root, which the player typed: checked, and said plainly when it is not Zero Hour
	const std::string argument = argument_value(arguments, "-root");
	if (!argument.empty()) {
		if (InstallFallback_Is_Zero_Hour_Folder(argument)) {
			choice.root = argument;
			choice.source = FALLBACK_FROM_ARGUMENT;
		} else {
			choice.problem = "\"" + argument + "\", given with -root, is not a Command & Conquer Generals Zero Hour "
				"folder: it has no INIZH.big.\n\nGive -root the folder Zero Hour is installed in, the one with "
				"INIZH.big in it.";
		}
		return choice;
	}

	// 2. a launcher's install: the game is where it always was, and nothing falls back
	if (InstallFallback_Is_Zero_Hour_Folder(executable_folder)) {
		choice.source = FALLBACK_BESIDE_EXE;
		return choice;
	}

	// 3. the known places, the first that is Zero Hour
	for (size_t i = 0; i < candidates.size(); ++i) {
		if (InstallFallback_Is_Zero_Hour_Folder(candidates[i])) {
			choice.root = candidates[i];
			choice.source = FALLBACK_FROM_KNOWN_PLACE;
			return choice;
		}
	}

	choice.problem = "Command & Conquer Generals Zero Hour was not found: this generals.exe is not in its folder, "
		"and neither the registry, Steam nor the usual install folders name one that holds INIZH.big.\n\n"
		"Start the game with -root followed by the folder Zero Hour is installed in, in quotes.";
	return choice;
}

#if defined(_WIN32)

namespace {

std::string registry_string(HKEY hive, const char * key, const char * value, REGSAM view)
{
	HKEY handle = NULL;
	if (RegOpenKeyExA(hive, key, 0, KEY_READ | view, &handle) != ERROR_SUCCESS) {
		return std::string();
	}
	char buffer[MAX_PATH * 2];
	DWORD size = sizeof(buffer) - 1;
	DWORD type = 0;
	std::string result;
	if (RegQueryValueExA(handle, value, NULL, &type, reinterpret_cast<BYTE *>(buffer), &size) == ERROR_SUCCESS
			&& (type == REG_SZ || type == REG_EXPAND_SZ)) {
		buffer[size < sizeof(buffer) ? size : sizeof(buffer) - 1] = 0;
		result = buffer;
	}
	RegCloseKey(handle);
	return result;
}

// Both views: EA's installers were 32-bit and wrote under WOW6432Node, which a 64-bit process does not
// see unless it asks.
void add_registry_string(std::vector<std::string> & list, HKEY hive, const char * key, const char * value)
{
	add_once(list, registry_string(hive, key, value, KEY_WOW64_32KEY));
	add_once(list, registry_string(hive, key, value, KEY_WOW64_64KEY));
}

std::string environment(const char * name)
{
	char buffer[MAX_PATH];
	const DWORD length = GetEnvironmentVariableA(name, buffer, sizeof(buffer));
	return (length > 0 && length < sizeof(buffer)) ? std::string(buffer) : std::string();
}

}  // namespace

std::vector<std::string> InstallFallback_Windows_Places()
{
	// The folder retail, the First Decade and the EA app registered for Zero Hour, and the folder Steam
	// recorded for each of the two Steam apps (2229870 and 2732960; the check keeps only Zero Hour's).
	std::vector<std::string> registered;
	add_registry_string(registered, HKEY_LOCAL_MACHINE,
		"SOFTWARE\\Electronic Arts\\EA Games\\Command and Conquer Generals Zero Hour", "InstallPath");
	add_registry_string(registered, HKEY_LOCAL_MACHINE,
		"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Steam App 2229870", "InstallLocation");
	add_registry_string(registered, HKEY_LOCAL_MACHINE,
		"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Steam App 2732960", "InstallLocation");

	// Steam itself, for its libraries: the user's SteamPath, then the machine's InstallPath
	std::vector<std::string> steam;
	add_once(steam, registry_string(HKEY_CURRENT_USER, "Software\\Valve\\Steam", "SteamPath", 0));
	add_registry_string(steam, HKEY_LOCAL_MACHINE, "SOFTWARE\\Valve\\Steam", "InstallPath");

	std::vector<std::string> program;
	const char * const program_variables[] = { "ProgramFiles(x86)", "ProgramFiles" };
	const char * const inside[] = { "EA Games", "Origin Games", "GOG Games", "Command & Conquer The First Decade", "" };
	for (size_t v = 0; v < sizeof(program_variables) / sizeof(program_variables[0]); ++v) {
		const std::string folder = environment(program_variables[v]);
		if (folder.empty()) {
			continue;
		}
		for (size_t i = 0; i < sizeof(inside) / sizeof(inside[0]); ++i) {
			add_once(program, InstallFallback_Join(folder, inside[i]));
		}
	}
	const std::string drive = environment("SystemDrive");
	if (!drive.empty()) {
		add_once(program, drive + "\\GOG Games");
		add_once(program, drive + "\\Games");
	}

	return InstallFallback_Known_Places(registered, steam, program);
}

#endif // _WIN32
