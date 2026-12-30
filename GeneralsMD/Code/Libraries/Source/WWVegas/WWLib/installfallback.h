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

// installfallback.h: the Zero Hour folder a generals.exe started outside it reads the game from.

/* On Windows the game is rooted at the executable's own folder, and a launcher's install puts the exe
	 into the player's Zero Hour folder, beside INIZH.big.  A build is not there: build.bat leaves it in
	 GeneralsMD\Run with the fork's own data (Data\INI, Data\Cursors, the Reforged art) and none of the
	 player's.  Rather than have every developer copy a gigabyte of .big files beside it, the exe finds the
	 player's Zero Hour (WinMain asks InstallFallback_Choose) and every relative read the working directory
	 cannot answer is answered from there.  The working directory stays the exe's: every write, the
	 Data\INI\INIZH.big deletion in GameEngine::init included, lands in the build's folder, never in the
	 player's install.  What the exe's folder holds wins, exactly as it does where a launcher copied the
	 same files over the install, so the two layouts read the same files.

	 Where it looks, the first that holds INIZH.big:
	   1. "-root <folder>" on the command line;
	   2. the exe's own folder: a launcher's install, and nothing falls back at all;
	   3. the known places (InstallFallback_Windows_Places on Windows): the folder Zero Hour registered,
	      every Steam library, Steam's own record of the app, and the EA, Origin and GOG folders under
	      Program Files.

	 Off Windows the root stays empty and InstallFallback_Resolve hands every path back unchanged: the
	 POSIX start-up has its own install root and overlays (PosixInstallRoot.h, posixpath.h).  Everything
	 but the registry is plain logic over the file system and tested on every platform
	 (test_install_fallback). */

#ifndef INSTALLFALLBACK_H
#define INSTALLFALLBACK_H

#include <string>
#include <vector>

/// The folder relative reads fall back to, "" for none.  Set once by WinMain, before the engine exists.
void InstallFallback_Set_Root(const std::string & folder);
const std::string & InstallFallback_Root();

/// FALSE for "C:\...", "\\server\..." and "\..." and anything else not under the working directory.
bool InstallFallback_Is_Relative(const char * path);

/// folder and name with one separator between them.
std::string InstallFallback_Join(const std::string & folder, const std::string & name);

/** The path to read `path` from: unchanged when there is no root, when it is not relative or when the
	* working directory has it; the root's copy when only the root has it; unchanged when neither does, so
	* the caller's own failure is what it always was. */
std::string InstallFallback_Resolve(const char * path);

/// A folder with Zero Hour's INIZH.big at its top level.
bool InstallFallback_Is_Zero_Hour_Folder(const std::string & folder);

/** The Steam libraries of one Steam folder: the folder itself, then every "path" its
	* steamapps\libraryfolders.vdf lists, in file order, without repeats. */
std::vector<std::string> InstallFallback_Steam_Libraries(const std::string & steam_folder);

/** The places Zero Hour is looked for, in order: each folder in `registered` as it is, then each Steam
	* library's steamapps\common\<name> and each of `program_folders`' <name>, for every name Zero Hour's
	* folder has on the installs players have.  Candidates only: nothing is checked. */
std::vector<std::string> InstallFallback_Known_Places(const std::vector<std::string> & registered,
	const std::vector<std::string> & steam_folders, const std::vector<std::string> & program_folders);

enum InstallFallbackSource
{
	FALLBACK_NOT_FOUND,			///< nowhere: no root, and `problem` says so
	FALLBACK_BESIDE_EXE,		///< the exe is in its Zero Hour folder: no root
	FALLBACK_FROM_ARGUMENT,		///< -root
	FALLBACK_FROM_KNOWN_PLACE	///< the first of the candidates that is Zero Hour
};

struct InstallFallbackChoice
{
	std::string root;				///< the folder for InstallFallback_Set_Root, "" for none
	InstallFallbackSource source;
	std::string problem;			///< why there is none, for the player; "" when there is one or none is needed
};

/// Steps 1 to 3 above.  `arguments` is argv[1..]; `candidates` is InstallFallback_Known_Places' answer.
InstallFallbackChoice InstallFallback_Choose(const std::vector<std::string> & arguments,
	const std::string & executable_folder, const std::vector<std::string> & candidates);

#if defined(_WIN32)
/// InstallFallback_Known_Places for this machine: its registry and its Program Files folders.
std::vector<std::string> InstallFallback_Windows_Places();
#endif

#endif // INSTALLFALLBACK_H
