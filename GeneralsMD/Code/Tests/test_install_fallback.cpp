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

/*
 * installfallback.h: the Zero Hour folder a generals.exe outside it reads the game from.
 *
 * Built in a temporary folder: a build's folder with its own copy of one file, a Zero Hour folder, a
 * folder that is not Zero Hour, and a Steam folder whose libraryfolders.vdf names a second library that
 * holds Zero Hour under Steam's own folder name, spaces and all.  The working directory is the build's,
 * as WinMain leaves it.
 *
 * What it cannot see: the registry (InstallFallback_Windows_Places), and the engine's readers that go
 * through InstallFallback_Resolve (Win32LocalFileSystem, the Bink player, the cursors, the splash).
 */

#include "test_harness.h"

#include "installfallback.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

#if defined(_WIN32)
#include <direct.h>
#include <process.h>
#define make_folder(path) _mkdir(path)
#define change_folder(path) _chdir(path)
#define process_id() _getpid()
static const char SEP = '\\';
#else
#include <sys/stat.h>
#include <unistd.h>
#define make_folder(path) mkdir((path), 0777)
#define change_folder(path) chdir(path)
#define process_id() getpid()
static const char SEP = '/';
#endif

namespace {

std::string s_base;
std::string s_previous_folder;

std::string at(const std::string & relative)
{
	std::string path = s_base;
	path += SEP;
	for (size_t i = 0; i < relative.size(); ++i) {
		path += (relative[i] == '/') ? SEP : relative[i];
	}
	return path;
}

void folder(const std::string & path)
{
	std::string partial;
	for (size_t i = 0; i < path.size(); ++i) {
		partial += path[i];
		if ((path[i] == SEP && i > 0 && path[i - 1] != ':') || i + 1 == path.size()) {
			make_folder(partial.c_str());
		}
	}
}

void file(const std::string & path, const char * text = "x")
{
	folder(path.substr(0, path.rfind(SEP)));
	FILE * f = fopen(path.c_str(), "wb");
	if (f != NULL) {
		fputs(text, f);
		fclose(f);
	}
}

std::string read(const std::string & path)
{
	FILE * f = fopen(path.c_str(), "rb");
	if (f == NULL) {
		return std::string();
	}
	char buffer[64];
	const size_t got = fread(buffer, 1, sizeof(buffer), f);
	fclose(f);
	return std::string(buffer, got);
}

// A path written into libraryfolders.vdf as Steam writes it: every backslash escaped.
std::string vdf_escaped(const std::string & path)
{
	std::string escaped;
	for (size_t i = 0; i < path.size(); ++i) {
		if (path[i] == '\\') {
			escaped += '\\';
		}
		escaped += path[i];
	}
	return escaped;
}

const char STEAM_NAME[] = "Command & Conquer Generals - Zero Hour";

void build()
{
	if (!s_base.empty()) {
		return;
	}
	const char * temp = getenv("TEMP");
	if (temp == NULL || *temp == 0) {
		temp = getenv("TMPDIR");
	}
	if (temp == NULL || *temp == 0) {
		temp = "/tmp";
	}
	s_base = temp;
	while (!s_base.empty() && (s_base[s_base.size() - 1] == '/' || s_base[s_base.size() - 1] == '\\')) {
		s_base.erase(s_base.size() - 1);
	}
	char unique[64];
	snprintf(unique, sizeof(unique), "%ctest_install_fallback_%d", SEP, (int)process_id());
	s_base += unique;
	folder(s_base);

	file(at("build/generals.exe"));
	file(at("build/Shared.ini"), "build");					// both folders have it: the build's wins
	file(at("build/Data/Cursors/Own.ani"));
	file(at("zh/INIZH.big"), "zh");
	file(at("zh/Shared.ini"), "zh");
	file(at("zh/Data/Movies/Intro.bik"), "movie");			// only the install has it
	file(at("notzh/readme.txt"));

	// Steam's own library holds nothing; its libraryfolders.vdf lists that library again and a second one,
	// which holds Zero Hour under Steam's folder name
	folder(at("steam/steamapps/common"));
	file(at("library2/steamapps/common/") + STEAM_NAME + SEP + "INIZH.big");
	const std::string vdf = "\"libraryfolders\"\n{\n\t\"0\"\n\t{\n\t\t\"path\"\t\t\"" + vdf_escaped(at("steam"))
		+ "\"\n\t}\n\t\"1\"\n\t{\n\t\t\"path\"\t\t\"" + vdf_escaped(at("library2")) + "\"\n\t\t\"label\"\t\t\"\"\n\t}\n}\n";
	file(at("steam/steamapps/libraryfolders.vdf"), vdf.c_str());
}

// Into the build's folder, as WinMain leaves the working directory, and back out after.
void enter_build()
{
	build();
	char previous[4096];
#if defined(_WIN32)
	s_previous_folder = _getcwd(previous, sizeof(previous)) != NULL ? previous : "";
#else
	s_previous_folder = getcwd(previous, sizeof(previous)) != NULL ? previous : "";
#endif
	change_folder(at("build").c_str());
}

void leave_build()
{
	InstallFallback_Set_Root(std::string());
	if (!s_previous_folder.empty()) {
		change_folder(s_previous_folder.c_str());
	}
}

std::vector<std::string> arguments(const char * first = NULL, const char * second = NULL)
{
	std::vector<std::string> list;
	if (first != NULL) {
		list.push_back(first);
	}
	if (second != NULL) {
		list.push_back(second);
	}
	return list;
}

std::string sub(const char * a, const char * b)
{
	return std::string(a) + SEP + b;
}

}  // namespace

TEST(install_fallback_tells_a_relative_path_from_one_that_names_its_place)
{
	CHECK(InstallFallback_Is_Relative("INIZH.big"));
	CHECK(InstallFallback_Is_Relative("Data\\INI\\GameData.ini"));
	CHECK(InstallFallback_Is_Relative("ZH_Generals\\Textures.big"));
	CHECK(InstallFallback_Is_Relative("..\\Command & Conquer Generals\\Textures.big"));
	CHECK(InstallFallback_Is_Relative(""));
	CHECK(!InstallFallback_Is_Relative("C:\\Games\\INIZH.big"));
	CHECK(!InstallFallback_Is_Relative("c:INIZH.big"));
	CHECK(!InstallFallback_Is_Relative("\\\\server\\share\\INIZH.big"));
	CHECK(!InstallFallback_Is_Relative("\\INIZH.big"));
	CHECK(!InstallFallback_Is_Relative("/Users/me/INIZH.big"));
	CHECK(!InstallFallback_Is_Relative(NULL));
}

TEST(install_fallback_joins_with_one_separator)
{
	CHECK_STR(InstallFallback_Join("a", "b").c_str(), sub("a", "b").c_str());
	CHECK_STR(InstallFallback_Join("a\\", "b").c_str(), "a\\b");
	CHECK_STR(InstallFallback_Join("a/", "b").c_str(), "a/b");
	CHECK_STR(InstallFallback_Join("", "b").c_str(), "b");
	CHECK_STR(InstallFallback_Join("a", "").c_str(), "a");
}

TEST(install_fallback_without_a_root_hands_every_path_back)
{
	enter_build();
	CHECK(InstallFallback_Root().empty());
	CHECK_STR(InstallFallback_Resolve("INIZH.big").c_str(), "INIZH.big");
	CHECK_STR(InstallFallback_Resolve("Shared.ini").c_str(), "Shared.ini");
	leave_build();
}

TEST(install_fallback_reads_what_only_the_install_has_from_the_install)
{
	enter_build();
	InstallFallback_Set_Root(at("zh"));

	// only the install has it: the install's
	CHECK_STR(InstallFallback_Resolve("INIZH.big").c_str(), (at("zh") + SEP + "INIZH.big").c_str());
	const std::string movie = sub(sub("Data", "Movies").c_str(), "Intro.bik");
	CHECK_STR(InstallFallback_Resolve(movie.c_str()).c_str(), (at("zh") + SEP + movie).c_str());
	CHECK_STR(read(InstallFallback_Resolve(movie.c_str())).c_str(), "movie");

	// both have it: the build's, as where a launcher copied the build's files over the install
	CHECK_STR(InstallFallback_Resolve("Shared.ini").c_str(), "Shared.ini");
	CHECK_STR(read(InstallFallback_Resolve("Shared.ini")).c_str(), "build");
	const std::string cursor = sub(sub("Data", "Cursors").c_str(), "Own.ani");
	CHECK_STR(InstallFallback_Resolve(cursor.c_str()).c_str(), cursor.c_str());

	// neither: unchanged, so the caller fails as it always did
	CHECK_STR(InstallFallback_Resolve("Missing.big").c_str(), "Missing.big");

	// a path that names its own place is never moved
	const std::string absolute = at("notzh") + SEP + "INIZH.big";
	CHECK_STR(InstallFallback_Resolve(absolute.c_str()).c_str(), absolute.c_str());
	leave_build();
}

TEST(install_fallback_knows_a_zero_hour_folder_by_its_inizh_big)
{
	build();
	CHECK(InstallFallback_Is_Zero_Hour_Folder(at("zh")));
	CHECK(!InstallFallback_Is_Zero_Hour_Folder(at("notzh")));
	CHECK(!InstallFallback_Is_Zero_Hour_Folder(at("build")));
	CHECK(!InstallFallback_Is_Zero_Hour_Folder(at("nowhere")));
	CHECK(!InstallFallback_Is_Zero_Hour_Folder(""));
}

TEST(install_fallback_lists_every_steam_library_once)
{
	build();
	const std::vector<std::string> libraries = InstallFallback_Steam_Libraries(at("steam"));
	CHECK_EQ(libraries.size(), (size_t)2);
	if (libraries.size() == 2) {
		CHECK_STR(libraries[0].c_str(), at("steam").c_str());
		CHECK_STR(libraries[1].c_str(), at("library2").c_str());
	}
	// a Steam folder with no libraryfolders.vdf is its own one library
	CHECK_EQ(InstallFallback_Steam_Libraries(at("notzh")).size(), (size_t)1);
	CHECK(InstallFallback_Steam_Libraries("").empty());
}

TEST(install_fallback_tries_the_registered_folder_then_steam_then_program_files)
{
	build();
	const std::vector<std::string> places = InstallFallback_Known_Places(
		std::vector<std::string>(1, at("registered")), std::vector<std::string>(1, at("steam")),
		std::vector<std::string>(1, at("program")));
	CHECK(!places.empty());
	if (places.empty()) {
		return;
	}
	CHECK_STR(places[0].c_str(), at("registered").c_str());

	const std::string steam_zh = at("library2/steamapps/common/") + STEAM_NAME;
	const std::string program_zh = at("program") + SEP + STEAM_NAME;
	size_t steam_at = places.size();
	size_t program_at = places.size();
	for (size_t i = 0; i < places.size(); ++i) {
		if (places[i] == steam_zh) {
			steam_at = i;
		}
		if (places[i] == program_zh) {
			program_at = i;
		}
	}
	CHECK(steam_at < places.size());
	CHECK(program_at < places.size());
	CHECK(steam_at < program_at);
}

TEST(install_fallback_takes_a_root_given_with_minus_root)
{
	build();
	const InstallFallbackChoice choice = InstallFallback_Choose(arguments("-root", at("zh").c_str()), at("build"),
		std::vector<std::string>());
	CHECK_EQ(choice.source, FALLBACK_FROM_ARGUMENT);
	CHECK_STR(choice.root.c_str(), at("zh").c_str());
	CHECK(choice.problem.empty());

	// in any case, as the engine reads its switches
	const InstallFallbackChoice upper = InstallFallback_Choose(arguments("-ROOT", at("zh").c_str()), at("build"),
		std::vector<std::string>());
	CHECK_EQ(upper.source, FALLBACK_FROM_ARGUMENT);
}

TEST(install_fallback_says_why_a_minus_root_that_is_not_zero_hour_is_refused)
{
	build();
	const InstallFallbackChoice choice = InstallFallback_Choose(arguments("-root", at("notzh").c_str()), at("build"),
		std::vector<std::string>(1, at("zh")));
	CHECK_EQ(choice.source, FALLBACK_NOT_FOUND);
	CHECK(choice.root.empty());
	CHECK(choice.problem.find("INIZH.big") != std::string::npos);
	CHECK(choice.problem.find(at("notzh")) != std::string::npos);
}

TEST(install_fallback_changes_nothing_for_an_exe_in_its_zero_hour_folder)
{
	build();
	const InstallFallbackChoice choice = InstallFallback_Choose(arguments(), at("zh"),
		std::vector<std::string>(1, at("library2")));
	CHECK_EQ(choice.source, FALLBACK_BESIDE_EXE);
	CHECK(choice.root.empty());
	CHECK(choice.problem.empty());
}

TEST(install_fallback_finds_zero_hour_in_a_steam_library)
{
	build();
	const std::vector<std::string> places = InstallFallback_Known_Places(
		std::vector<std::string>(1, at("notzh")), std::vector<std::string>(1, at("steam")), std::vector<std::string>());
	const InstallFallbackChoice choice = InstallFallback_Choose(arguments("-win"), at("build"), places);
	CHECK_EQ(choice.source, FALLBACK_FROM_KNOWN_PLACE);
	CHECK_STR(choice.root.c_str(), (at("library2/steamapps/common/") + STEAM_NAME).c_str());
}

TEST(install_fallback_says_so_when_zero_hour_is_nowhere)
{
	build();
	const InstallFallbackChoice choice = InstallFallback_Choose(arguments(), at("build"),
		std::vector<std::string>(1, at("notzh")));
	CHECK_EQ(choice.source, FALLBACK_NOT_FOUND);
	CHECK(choice.root.empty());
	CHECK(choice.problem.find("-root") != std::string::npos);
}
