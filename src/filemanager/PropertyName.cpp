// Adapted from 7-Zip CPP/7zip/UI/FileManager/PropertyName.cpp (0766b73).
// Igor Pavlov, LGPL-2.1-or-later; see third_party/7zip/License.txt.
#include "filemanager/PropertyName.h"
#include "7zip/PropID.h"
#include "Common/IntToString.h"
#include "localization/qttranslationcatalog.h"
#include <QCoreApplication>

namespace {
struct PropertyCaption {
    PROPID property;
    const char *source;
};

constexpr PropertyCaption captions[] = {
    {kpidPath, QT_TRANSLATE_NOOP("ArchiveProperties", "Path")},
    {kpidName, QT_TRANSLATE_NOOP("ArchiveProperties", "Name")},
    {kpidExtension, QT_TRANSLATE_NOOP("ArchiveProperties", "Extension")},
    {kpidIsDir, QT_TRANSLATE_NOOP("ArchiveProperties", "Folder")},
    {kpidSize, QT_TRANSLATE_NOOP("ArchiveProperties", "Size")},
    {kpidPackSize, QT_TRANSLATE_NOOP("ArchiveProperties", "Packed size")},
    {kpidAttrib, QT_TRANSLATE_NOOP("ArchiveProperties", "Attributes")},
    {kpidCTime, QT_TRANSLATE_NOOP("ArchiveProperties", "Created")},
    {kpidATime, QT_TRANSLATE_NOOP("ArchiveProperties", "Accessed")},
    {kpidMTime, QT_TRANSLATE_NOOP("ArchiveProperties", "Modified")},
    {kpidSolid, QT_TRANSLATE_NOOP("ArchiveProperties", "Solid")},
    {kpidCommented, QT_TRANSLATE_NOOP("ArchiveProperties", "Commented")},
    {kpidEncrypted, QT_TRANSLATE_NOOP("ArchiveProperties", "Encrypted")},
    {kpidSplitBefore, QT_TRANSLATE_NOOP("ArchiveProperties", "Split Before")},
    {kpidSplitAfter, QT_TRANSLATE_NOOP("ArchiveProperties", "Split After")},
    {kpidDictionarySize, QT_TRANSLATE_NOOP("ArchiveProperties", "Dictionary")},
    {kpidCRC, QT_TRANSLATE_NOOP("ArchiveProperties", "CRC")},
    {kpidType, QT_TRANSLATE_NOOP("ArchiveProperties", "Type")},
    {kpidIsAnti, QT_TRANSLATE_NOOP("ArchiveProperties", "Anti")},
    {kpidMethod, QT_TRANSLATE_NOOP("ArchiveProperties", "Method")},
    {kpidHostOS, QT_TRANSLATE_NOOP("ArchiveProperties", "Host OS")},
    {kpidFileSystem, QT_TRANSLATE_NOOP("ArchiveProperties", "File System")},
    {kpidUser, QT_TRANSLATE_NOOP("ArchiveProperties", "User")},
    {kpidGroup, QT_TRANSLATE_NOOP("ArchiveProperties", "Group")},
    {kpidBlock, QT_TRANSLATE_NOOP("ArchiveProperties", "Block")},
    {kpidComment, QT_TRANSLATE_NOOP("ArchiveProperties", "Comment")},
    {kpidPosition, QT_TRANSLATE_NOOP("ArchiveProperties", "Position")},
    {kpidPrefix, QT_TRANSLATE_NOOP("ArchiveProperties", "Path Prefix")},
    {kpidNumSubDirs, QT_TRANSLATE_NOOP("ArchiveProperties", "Folders")},
    {kpidNumSubFiles, QT_TRANSLATE_NOOP("ArchiveProperties", "Files")},
    {kpidUnpackVer, QT_TRANSLATE_NOOP("ArchiveProperties", "Version")},
    {kpidVolume, QT_TRANSLATE_NOOP("ArchiveProperties", "Volume")},
    {kpidIsVolume, QT_TRANSLATE_NOOP("ArchiveProperties", "Multivolume")},
    {kpidOffset, QT_TRANSLATE_NOOP("ArchiveProperties", "Offset")},
    {kpidLinks, QT_TRANSLATE_NOOP("ArchiveProperties", "Links")},
    {kpidNumBlocks, QT_TRANSLATE_NOOP("ArchiveProperties", "Blocks")},
    {kpidNumVolumes, QT_TRANSLATE_NOOP("ArchiveProperties", "Volumes")},
    {kpidBit64, QT_TRANSLATE_NOOP("ArchiveProperties", "64-bit")},
    {kpidBigEndian, QT_TRANSLATE_NOOP("ArchiveProperties", "Big-endian")},
    {kpidCpu, QT_TRANSLATE_NOOP("ArchiveProperties", "CPU")},
    {kpidPhySize, QT_TRANSLATE_NOOP("ArchiveProperties", "Physical Size")},
    {kpidHeadersSize, QT_TRANSLATE_NOOP("ArchiveProperties", "Headers Size")},
    {kpidChecksum, QT_TRANSLATE_NOOP("ArchiveProperties", "Checksum")},
    {kpidCharacts, QT_TRANSLATE_NOOP("ArchiveProperties", "Characteristics")},
    {kpidVa, QT_TRANSLATE_NOOP("ArchiveProperties", "Virtual Address")},
    {kpidId, QT_TRANSLATE_NOOP("ArchiveProperties", "ID")},
    {kpidShortName, QT_TRANSLATE_NOOP("ArchiveProperties", "Short Name")},
    {kpidCreatorApp, QT_TRANSLATE_NOOP("ArchiveProperties", "Creator Application")},
    {kpidSectorSize, QT_TRANSLATE_NOOP("ArchiveProperties", "Sector Size")},
    {kpidPosixAttrib, QT_TRANSLATE_NOOP("ArchiveProperties", "Mode")},
    {kpidSymLink, QT_TRANSLATE_NOOP("ArchiveProperties", "Symbolic Link")},
    {kpidError, QT_TRANSLATE_NOOP("ArchiveProperties", "Error")},
    {kpidTotalSize, QT_TRANSLATE_NOOP("ArchiveProperties", "Total Size")},
    {kpidFreeSpace, QT_TRANSLATE_NOOP("ArchiveProperties", "Free Space")},
    {kpidClusterSize, QT_TRANSLATE_NOOP("ArchiveProperties", "Cluster Size")},
    {kpidVolumeName, QT_TRANSLATE_NOOP("ArchiveProperties", "Label")},
    {kpidLocalName, QT_TRANSLATE_NOOP("ArchiveProperties", "Local Name")},
    {kpidProvider, QT_TRANSLATE_NOOP("ArchiveProperties", "Provider")},
    {kpidNtSecure, QT_TRANSLATE_NOOP("ArchiveProperties", "NT Security")},
    {kpidIsAltStream, QT_TRANSLATE_NOOP("ArchiveProperties", "Alternate Stream")},
    {kpidIsAux, QT_TRANSLATE_NOOP("ArchiveProperties", "Aux")},
    {kpidIsDeleted, QT_TRANSLATE_NOOP("ArchiveProperties", "Deleted")},
    {kpidIsTree, QT_TRANSLATE_NOOP("ArchiveProperties", "Is Tree")},
    {kpidSha1, QT_TRANSLATE_NOOP("ArchiveProperties", "SHA-1")},
    {kpidSha256, QT_TRANSLATE_NOOP("ArchiveProperties", "SHA-256")},
    {kpidErrorType, QT_TRANSLATE_NOOP("ArchiveProperties", "Error Type")},
    {kpidNumErrors, QT_TRANSLATE_NOOP("ArchiveProperties", "Errors")},
    {kpidErrorFlags, QT_TRANSLATE_NOOP("ArchiveProperties", "Errors")},
    {kpidWarningFlags, QT_TRANSLATE_NOOP("ArchiveProperties", "Warnings")},
    {kpidWarning, QT_TRANSLATE_NOOP("ArchiveProperties", "Warning")},
    {kpidNumStreams, QT_TRANSLATE_NOOP("ArchiveProperties", "Streams")},
    {kpidNumAltStreams, QT_TRANSLATE_NOOP("ArchiveProperties", "Alternate Streams")},
    {kpidAltStreamsSize, QT_TRANSLATE_NOOP("ArchiveProperties", "Alternate Streams Size")},
    {kpidVirtualSize, QT_TRANSLATE_NOOP("ArchiveProperties", "Virtual Size")},
    {kpidUnpackSize, QT_TRANSLATE_NOOP("ArchiveProperties", "Unpack Size")},
    {kpidTotalPhySize, QT_TRANSLATE_NOOP("ArchiveProperties", "Total Physical Size")},
    {kpidVolumeIndex, QT_TRANSLATE_NOOP("ArchiveProperties", "Volume Index")},
    {kpidSubType, QT_TRANSLATE_NOOP("ArchiveProperties", "SubType")},
    {kpidShortComment, QT_TRANSLATE_NOOP("ArchiveProperties", "Short Comment")},
    {kpidCodePage, QT_TRANSLATE_NOOP("ArchiveProperties", "Code Page")},
    {kpidIsNotArcType, QT_TRANSLATE_NOOP("ArchiveProperties", "Is not archive type")},
    {kpidPhySizeCantBeDetected,
     QT_TRANSLATE_NOOP("ArchiveProperties", "Physical Size can't be detected")},
    {kpidZerosTailIsAllowed, QT_TRANSLATE_NOOP("ArchiveProperties", "Zeros Tail Is Allowed")},
    {kpidTailSize, QT_TRANSLATE_NOOP("ArchiveProperties", "Tail Size")},
    {kpidEmbeddedStubSize, QT_TRANSLATE_NOOP("ArchiveProperties", "Embedded Stub Size")},
    {kpidNtReparse, QT_TRANSLATE_NOOP("ArchiveProperties", "Link")},
    {kpidHardLink, QT_TRANSLATE_NOOP("ArchiveProperties", "Hard Link")},
    {kpidINode, QT_TRANSLATE_NOOP("ArchiveProperties", "iNode")},
    {kpidStreamId, QT_TRANSLATE_NOOP("ArchiveProperties", "Stream ID")},
    {kpidReadOnly, QT_TRANSLATE_NOOP("ArchiveProperties", "Read-only")},
    {kpidOutName, QT_TRANSLATE_NOOP("ArchiveProperties", "Out Name")},
    {kpidCopyLink, QT_TRANSLATE_NOOP("ArchiveProperties", "Copy Link")},
    {kpidArcFileName, QT_TRANSLATE_NOOP("ArchiveProperties", "Archive file name")},
    {kpidIsHash, QT_TRANSLATE_NOOP("ArchiveProperties", "Checksum file")},
    {kpidChangeTime, QT_TRANSLATE_NOOP("ArchiveProperties", "Metadata changed")},
    {kpidUserId, QT_TRANSLATE_NOOP("ArchiveProperties", "User ID")},
    {kpidGroupId, QT_TRANSLATE_NOOP("ArchiveProperties", "Group ID")},
    {kpidDeviceMajor, QT_TRANSLATE_NOOP("ArchiveProperties", "Device Major")},
    {kpidDeviceMinor, QT_TRANSLATE_NOOP("ArchiveProperties", "Device Minor")},
    {kpidDevMajor, QT_TRANSLATE_NOOP("ArchiveProperties", "File device major number")},
    {kpidDevMinor, QT_TRANSLATE_NOOP("ArchiveProperties", "File device minor number")},
};
} // namespace

UString GetNameOfProperty(PROPID propID, const wchar_t *name) {
    for (const auto &caption : captions) {
        if (caption.property == propID) {
            const auto text = QtTranslatedApplicationText("ArchiveProperties", caption.source);
            return UString(text.toStdWString().c_str());
        }
    }
    if (name)
        return name;
    wchar_t temp[16];
    ConvertUInt32ToString(propID, temp);
    return temp;
}
