/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

//////// BIGFileSystem.cpp ///////////////////////////
// Bryan Cleveland, August 2002
/////////////////////////////////////////////////////////////

#include "PreRTS.h"

#include "Common/BIGFileSystem.h"

#include "Common/AudioAffect.h"
#include "Common/ArchiveFile.h"
#include "Common/file.h"
#include "Common/GameAudio.h"
#include "Common/GameMemory.h"
#include "Common/LocalFileSystem.h"
#include "Common/CommandLine.h"
#include <cstdio>
#include <cstring>

#if RTS_ZEROHOUR
#include "Common/Registry.h"
#endif

#include "Utility/endian_compat.h"

#include <vector>
#if defined(RTS_HAS_NETCODE) && defined(RTS_ZEROHOUR)
#include "GameNetwork/Net/ModFingerprint.h"
// TheSuperHackers @fix CTO2 2026-12-14 WO-4: include mod bytes in the existing match compatibility check.
static bool checkingMods() {
    return TheGlobalData->m_dedicated || TheGlobalData->m_netClientAddr.isNotEmpty() || TheGlobalData->m_connectAddr.isNotEmpty();
}
static void fingerprintMod(const char* path, bool loaded) {
    if (checkingMods() && (!loaded || !Net::modFingerprint.append(path))) {
        std::fprintf(stderr,"[ModHash] Cannot load or fingerprint mod archive: %s\n",path);
        std::exit(2);
    }
}
#endif


static const char BIGFileIdentifier[] = { 'B', 'I', 'G', 'F' };

struct BIGFileHeader {
	char identifier[sizeof(BIGFileIdentifier)];
	UnsignedInt archiveFileSize; // little endian, retail reads it as Int so 2 GB max
	UnsignedInt numFiles; // big endian
	UnsignedInt firstEntryOffset; // big endian
};

struct BIGFileEntryHeader {
	UnsignedInt fileOffset; // big endian
	UnsignedInt fileSize; // big endian
};

static_assert(sizeof(BIGFileHeader) == 16, "Incorrect BIG header size");
static_assert(sizeof(BIGFileEntryHeader) == 8, "Incorrect BIG entry header size");

// Returns the length of the string, or -1 if it is truncated or does not fit the buffer.
static Int readNullTerminatedString(File *fp, char *buffer, Int bufferSize) {
	for (Int i = 0; i < bufferSize; ++i) {
		if (fp->read(buffer + i, 1) != 1) {
			return -1;
		}
		if (buffer[i] == 0) {
			return i;
		}
	}
	return -1;
}

BIGFileSystem::BIGFileSystem() : ArchiveFileSystem() {
}

BIGFileSystem::~BIGFileSystem() {
}

void BIGFileSystem::init() {
	DEBUG_ASSERTCRASH(TheLocalFileSystem != nullptr, ("TheLocalFileSystem must be initialized before TheArchiveFileSystem."));
	if (TheLocalFileSystem == nullptr) {
		return;
	}

	loadArchiveFilesFromDirectory("", "*.big");

	// TheSuperHackers @feature CryoTheRenegade 17/10/2026 Load the -dataDir folders in the listed order.
	// Files in the working directory take priority over those in any -dataDir folder, and earlier folders take priority over later ones.
	if (TheGlobalData != nullptr)
	{
		const std::vector<AsciiString>& dataDirs = TheGlobalData->m_dataDirs;
		for (std::vector<AsciiString>::const_iterator it = dataDirs.begin(); it != dataDirs.end(); ++it)
		{
			if (!loadArchiveFilesFromDirectory(*it, "*.big"))
			{
				DEBUG_LOG(("Data dir '%s' has no .big files. Skipping it.", it->str()));
			}
		}
	}

#if RTS_ZEROHOUR
    // load original Generals assets
    AsciiString installPath;
    GetStringFromGeneralsRegistry("", "InstallPath", installPath );
    if (!installPath.isEmpty())
      loadArchiveFilesFromDirectory(installPath, "*.big");
#endif
}

void BIGFileSystem::reset() {
}

void BIGFileSystem::update() {
}

void BIGFileSystem::postProcessLoad() {
}

ArchiveFile * BIGFileSystem::openArchiveFile(const Char *filename) {
	File *fp = TheLocalFileSystem->openFile(filename, File::READ | File::BINARY);
	AsciiString archiveFileName;
	archiveFileName = filename;
	archiveFileName.toLower();
	UnsignedInt archiveFileSize = 0;
	UnsignedInt numLittleFiles = 0;
	BIGFileHeader header;

	DEBUG_LOG(("BIGFileSystem::openArchiveFile - opening BIG file %s", filename));

	if (fp == nullptr) {
		DEBUG_CRASH(("Could not open archive file %s for parsing", filename));
		return nullptr;
	}

	AsciiString asciibuf;
	char buffer[_MAX_PATH];
	if (fp->read(&header, sizeof(header)) != sizeof(header) || memcmp(header.identifier, BIGFileIdentifier, sizeof(BIGFileIdentifier)) != 0) {
		DEBUG_CRASH(("Error reading BIG file header in file %s", filename));
		fp->close();
		fp = nullptr;
		return nullptr;
	}

	archiveFileSize = letoh(header.archiveFileSize);
	numLittleFiles = betoh(header.numFiles);

	DEBUG_LOG(("BIGFileSystem::openArchiveFile - size of archive file is %u bytes", archiveFileSize));

//	char t;

	DEBUG_LOG(("BIGFileSystem::openArchiveFile - %u are contained in archive", numLittleFiles));
//	for (Int i = 0; i < 2; ++i) {
//		t = buffer[i];
//		buffer[i] = buffer[(4-i)-1];
//		buffer[(4-i)-1] = t;
//	}

	// read in each directory listing.
	ArchivedFileInfo fileInfo;
	ArchiveFile *archiveFile = NEW ArchiveFile(filename, AsciiString::TheEmptyString);

	Bool corrupt = FALSE;
	for (UnsignedInt i = 0; i < numLittleFiles; ++i) {
		BIGFileEntryHeader entry;
		if (fp->read(&entry, sizeof(entry)) != sizeof(entry)) {
			corrupt = TRUE;
			break;
		}

		fileInfo.m_archiveFilename = archiveFileName;
		fileInfo.m_offset = betoh(entry.fileOffset);
		fileInfo.m_size = betoh(entry.fileSize);

		// read in the path name of the file.
		const Int pathIndex = readNullTerminatedString(fp, buffer, sizeof(buffer));
		if (pathIndex < 0) {
			corrupt = TRUE;
			break;
		}

		char *leafName = getFileName(buffer);

		fileInfo.m_filename = leafName;
		fileInfo.m_filename.toLower();
		*leafName = 0;

		AsciiString path;
		path = buffer;

		AsciiString debugpath;
		debugpath = path;
		debugpath.concat(fileInfo.m_filename);
//		DEBUG_LOG(("BIGFileSystem::openArchiveFile - adding file %s to archive file %s, file number %d", debugpath.str(), fileInfo.m_archiveFilename.str(), i));

		archiveFile->addFile(path, &fileInfo);
	}

	if (corrupt) {
		DEBUG_CRASH(("Truncated or corrupt directory in BIG file %s", filename));
		delete archiveFile;
		fp->close();
		fp = nullptr;
		return nullptr;
	}

	archiveFile->attachFile(fp);

	// leave fp open as the archive file will be using it.

	return archiveFile;
}

void BIGFileSystem::closeArchiveFile(const Char *filename) {
	// Need to close the specified big file
	ArchiveFileMap::iterator it =  m_archiveFileMap.find(filename);
	if (it == m_archiveFileMap.end()) {
		return;
	}

	if (stricmp(filename, MUSIC_BIG) == 0) {
		// Stop the current audio
		TheAudio->stopAudio(AudioAffect_Music);

		// No need to turn off other audio, as the lookups will just fail.
	}
	DEBUG_ASSERTCRASH(stricmp(filename, MUSIC_BIG) == 0, ("Attempting to close Archive file '%s', need to add code to handle its shutdown correctly.", filename));

	// may need to do some other processing here first.

	m_modArchives.erase(it->second);
	delete (it->second);
	m_archiveFileMap.erase(it);
}

void BIGFileSystem::closeAllArchiveFiles() {
}

void BIGFileSystem::closeAllFiles() {
}

Bool BIGFileSystem::loadArchiveFilesFromDirectory(AsciiString dir, AsciiString fileMask, Bool overwrite) {
	return loadArchiveFilesFromDirectoryInternal(dir, fileMask, overwrite, FALSE);
}

Bool BIGFileSystem::loadArchiveFilesFromDirectoryInternal(AsciiString dir, AsciiString fileMask, Bool overwrite, Bool isMod) {

	FilenameList filenameList;
	TheLocalFileSystem->getFileListInDirectory(dir, "", fileMask, filenameList, TRUE);

	Bool actuallyAdded = FALSE;
	FilenameListIter it = filenameList.begin();
	while (it != filenameList.end()) {
#if RTS_ZEROHOUR
		// TheSuperHackers @bugfix bobtista 18/11/2025 Skip duplicate INIZH.big in Data\INI to prevent CRC mismatches.
		// English, Chinese, and Korean SKUs shipped with two INIZH.big files (one in Run directory, one in Run\Data\INI).
		// The DeleteFile cleanup doesn't work on EA App/Origin installs because the folder is not writable, so we skip loading it instead.
		if (it->endsWithNoCase("Data\\INI\\INIZH.big") || it->endsWithNoCase("Data/INI/INIZH.big")) {
			it++;
			continue;
		}
#endif

		// An archive that is already loaded is not opened again, which would replace and leak the loaded one.
		// An overwrite still puts its files ahead of the files of the other archives.
		ArchiveFileMap::iterator loaded = m_archiveFileMap.find(*it);
		if (loaded != m_archiveFileMap.end()) {
			if (overwrite) {
				loadIntoDirectoryTree(loaded->second, TRUE);
				if (isMod)
					markModArchive(loaded->second);
#if defined(RTS_HAS_NETCODE) && defined(RTS_ZEROHOUR)
				if (isMod) fingerprintMod(it->str(),true);
#endif
				actuallyAdded = TRUE;
			}
			it++;
			continue;
		}

		ArchiveFile *archiveFile = openArchiveFile((*it).str());
#if defined(RTS_HAS_NETCODE) && defined(RTS_ZEROHOUR)
		if (isMod) fingerprintMod((*it).str(),archiveFile!=nullptr);
#endif

		if (archiveFile != nullptr) {
			DEBUG_LOG(("BIGFileSystem::loadArchiveFilesFromDirectory - loading %s into the directory tree.", (*it).str()));
			loadIntoDirectoryTree(archiveFile, overwrite);
			m_archiveFileMap[(*it)] = archiveFile;
			if (isMod)
				markModArchive(archiveFile);
			DEBUG_LOG(("BIGFileSystem::loadArchiveFilesFromDirectory - %s inserted into the archive file map.", (*it).str()));
			actuallyAdded = TRUE;
		}

		it++;
	}

	return actuallyAdded;
}

void BIGFileSystem::loadMods()
{
	if (TheGlobalData->m_modBIG.isNotEmpty())
	{
		ArchiveFile *archiveFile = openArchiveFile(TheGlobalData->m_modBIG.str());
#if defined(RTS_HAS_NETCODE) && defined(RTS_ZEROHOUR)
		fingerprintMod(TheGlobalData->m_modBIG.str(),archiveFile!=nullptr);
#endif

		if (archiveFile != nullptr) {
			DEBUG_LOG(("BIGFileSystem::loadMods - loading %s into the directory tree.", TheGlobalData->m_modBIG.str()));
			loadIntoDirectoryTree(archiveFile, TRUE);
			m_archiveFileMap[TheGlobalData->m_modBIG] = archiveFile;
			markModArchive(archiveFile);
			DEBUG_LOG(("BIGFileSystem::loadMods - %s inserted into the archive file map.", TheGlobalData->m_modBIG.str()));
		}
		else
		{
			DEBUG_LOG(("BIGFileSystem::loadMods - could not openArchiveFile(%s)", TheGlobalData->m_modBIG.str()));
		}
	}

	if (TheGlobalData->m_modDir.isNotEmpty())
	{
		Bool ret = loadArchiveFilesFromDirectoryInternal(TheGlobalData->m_modDir, "*.big", TRUE, TRUE);
#if defined(RTS_HAS_NETCODE) && defined(RTS_ZEROHOUR)
		// TheSuperHackers @fix CTO2 2026-12-14 Direct single-tier GenLauncher input, only without staged BIGs.
		if (!ret && checkingMods()) {
			FilenameList files;
			TheLocalFileSystem->getFileListInDirectory(TheGlobalData->m_modDir,"","*.gib",files,FALSE);
			// Match mod-stage.ps1: descending names, last archive wins.
			for (auto it=files.rbegin();it!=files.rend();++it) {
				ArchiveFile* archive=openArchiveFile(it->str());
				fingerprintMod(it->str(),archive!=nullptr);
				loadIntoDirectoryTree(archive,TRUE);
				m_archiveFileMap[*it]=archive;
				markModArchive(archive);
				ret=TRUE;
			}
		}
#endif
		(void)ret;
		DEBUG_ASSERTLOG(ret, ("loadArchiveFilesFromDirectory(%s) returned FALSE!", TheGlobalData->m_modDir.str()));
	}

	#if defined(RTS_HAS_NETCODE) && defined(RTS_ZEROHOUR)
	if (checkingMods() && TheGlobalData->m_modDir.isNotEmpty() && !Net::modFingerprint.count) {
		std::fprintf(stderr,"[ModHash] No mod archives loaded from directory\n");
		std::exit(2);
	}
	if (Net::modFingerprint.count)
		std::printf("[ModHash] archives=%u fingerprint=%08X\n",Net::modFingerprint.count,Net::modFingerprint.value);
#endif

	// TheSuperHackers @feature QA 2026-12-20 Client-only GenLauncher addons/patches (-clientMod), after the fingerprint
	// so they never break the match compatibility check. Never on the dedicated server.
	{
		AsciiString clientDir = CommandLine::getClientModDir();
		if (clientDir.isNotEmpty() && !TheGlobalData->m_dedicated && hasModArchives())
		{
			if (!clientDir.endsWith("\\") && !clientDir.endsWith("/"))
				clientDir.concat('\\');

			// "012_!Name.big" -> "!name.big": the launcher prefixes staged archives with their load order.
			struct Local
			{
				static AsciiString baseName(const AsciiString& path)
				{
					const char* s = path.str();
					const char* slash = strrchr(s, '\\');
					const char* slash2 = strrchr(s, '/');
					if (slash2 > slash) slash = slash2;
					if (slash) s = slash + 1;
					const char* p = s;
					while (*p >= '0' && *p <= '9') ++p;
					if (p != s && *p == '_') s = p + 1;
					AsciiString name(s);
					name.toLower();
					return name;
				}
			};

			FilenameList clientFiles;
			TheLocalFileSystem->getFileListInDirectory(clientDir, "", "*.big", clientFiles, FALSE);
			for (FilenameListIter it = clientFiles.begin(); it != clientFiles.end(); ++it)
			{
				AsciiString addonName = Local::baseName(*it);
				for (ArchiveFileMap::iterator m = m_archiveFileMap.begin(); m != m_archiveFileMap.end(); ++m)
				{
					if (m_modArchives.count(m->second) && Local::baseName(m->first) == addonName)
					{
						std::printf("[ClientMod] %s replaces %s\n", it->str(), m->first.str());
						unloadFromDirectoryTree(m->second);
					}
				}
			}
			Bool clientLoaded = loadArchiveFilesFromDirectoryInternal(clientDir, "*.big", TRUE, FALSE);
			for (FilenameListIter it = clientFiles.begin(); it != clientFiles.end(); ++it)
			{
				ArchiveFileMap::iterator a = m_archiveFileMap.find(*it);
				if (a != m_archiveFileMap.end())
					markModArchive(a->second); // same priority over loose files as the mod itself
			}
			if (clientLoaded)
				std::printf("[ClientMod] loaded %u client archive(s) from %s\n", (unsigned)clientFiles.size(), clientDir.str());
		}
	}
	if (hasModArchives() && TheFileSystem != nullptr)
	{
		TheFileSystem->clearFileExistCache();
	}
}
