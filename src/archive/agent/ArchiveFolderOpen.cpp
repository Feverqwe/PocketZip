// Agent/ArchiveFolderOpen.cpp
// Adapted from 7-Zip 0766b733fe3e06dd2a7f9a3cfbf2108ac73abd17.
// Igor Pavlov, LGPL-2.1-or-later; see third_party/7zip/License.txt.
// Source icon/association bodies and archive folder factory. The immutable
// retained catalog and per-opening backend service replace global loading.
#include "Common/StringToInt.h"
#include "archive/agent/Agent.h"

void CCodecIcons::LoadIcons(HMODULE m) {
    IconPairs.Clear();
    UString iconTypes;
#ifdef _WIN32
    constexpr UINT iconTypesResource = 100;
    int capacity = 256;
    for (;;) {
        const int length = ::LoadStringW(m, iconTypesResource,
                                         iconTypes.GetBuf(unsigned(capacity) - 1), capacity);
        iconTypes.ReleaseBuf_CalcLen(unsigned(length));
        if (length < capacity - 1)
            break;
        capacity *= 2;
    }
#else
    // Built-in Format7zF icon indices for platforms without Win32 resources.
    (void)m;
    iconTypes = L"7z:0 zip:1 rar:3 001:9 cab:7 iso:8 xz:23 txz:23 lzma:16 tar:13 cpio:12 "
                L"bz2:2 bzip2:2 tbz2:2 tbz:2 gz:14 gzip:14 tgz:14 tpz:14 zst:26 tzst:26 "
                L"lzh:6 lha:6 rpm:10 deb:11 arj:4 vhd:20 vhdx:20 wim:15 swm:15 esd:15 "
                L"fat:21 ntfs:22 dmg:17 hfs:18 xar:19 squashfs:24 apfs:25";
#endif
    UStringVector pairs;
    SplitString(iconTypes, pairs);
    FOR_VECTOR(i, pairs) {
        const UString &s = pairs[i];
        int pos = s.Find(L':');
        CIconPair iconPair;
        iconPair.IconIndex = -1;
        if (pos < 0)
            pos = (int)s.Len();
        else {
            const UString num = s.Ptr((unsigned)pos + 1);
            if (!num.IsEmpty()) {
                const wchar_t *end;
                iconPair.IconIndex = (int)ConvertStringToUInt32(num, &end);
                if (*end != 0)
                    continue;
            }
        }
        iconPair.Ext = s.Left((unsigned)pos);
        IconPairs.Add(iconPair);
    }
}

bool CCodecIcons::FindIconIndex(const UString &ext, int &iconIndex) const {
    iconIndex = -1;
    FOR_VECTOR(i, IconPairs) {
        const CIconPair &pair = IconPairs[i];
        if (ext.IsEqualTo_NoCase(pair.Ext)) {
            iconIndex = pair.IconIndex;
            return true;
        }
    }
    return false;
}

void CArchiveFolderManager::LoadFormats() {
    if (WasLoaded)
        return;
#ifdef _WIN32
    // External icon tables are available once codec discovery has completed.
    CodecIconsVector.Clear();
    if (_codecs)
        FOR_VECTOR(i, _codecs->Libs)
            CodecIconsVector.AddNew().LoadIcons(_codecs->Libs[i].Lib.Get_HMODULE());
    InternalIcons.LoadIcons(GetModuleHandleW(NULL));
#else
    InternalIcons.LoadIcons(NULL);
#endif
    WasLoaded = true;
}

static void AddIconExt(const CCodecIcons &lib, UString &dest) {
    FOR_VECTOR(i, lib.IconPairs) {
        dest.Add_Space_if_NotEmpty();
        dest += lib.IconPairs[i].Ext;
    }
}

HRESULT CArchiveFolderManager::GetExtensions(BSTR *extensions) {
    *extensions = NULL;
    LoadFormats();
    UString res;
    FOR_VECTOR(i, CodecIconsVector)
    AddIconExt(CodecIconsVector[i], res);
    AddIconExt(InternalIcons, res);
    return StringToBstr(res, extensions);
}

HRESULT CArchiveFolderManager::GetIconPath(const wchar_t *ext, BSTR *iconPath, Int32 *iconIndex) {
    *iconPath = NULL;
    *iconIndex = 0;
    LoadFormats();
    FOR_VECTOR(i, CodecIconsVector) {
        int ii;
        if (CodecIconsVector[i].FindIconIndex(ext, ii)) {
            const CCodecLib &lib = _codecs->Libs[i];
            *iconIndex = ii;
            return StringToBstr(fs2us(lib.Path), iconPath);
        }
    }
    int ii;
    if (InternalIcons.FindIconIndex(ext, ii)) {
        FString path;
        if (NWindows::NDLL::MyGetModuleFileName(path)) {
            *iconIndex = ii;
            return StringToBstr(fs2us(path), iconPath);
        }
    }
    return S_OK;
}

HRESULT CArchiveFolderManager::OpenFolderFile(IInStream *inStream, const wchar_t *filePath,
                                              const wchar_t *arcFormat,
                                              IFolderFolder **resultFolder, IProgress *progress) {
    CMyComPtr<IArchiveOpenCallback> openArchiveCallback;
    if (progress) {
        CMyComPtr<IProgress> progressWrapper = progress;
        progressWrapper.QueryInterface(IID_IArchiveOpenCallback, &openArchiveCallback);
    }
    CAgent *agent = new CAgent(_openServices);
    CMyComPtr<IInFolderArchive> archive = agent;

    const HRESULT res = archive->Open(inStream, filePath, arcFormat, NULL, openArchiveCallback);

    if (res != S_OK) {
        if (res != S_FALSE)
            return res;
        /* 20.01: we create folder even for Non-Open cases, if there is NonOpen_ErrorInfo
           information. So we can get error information from that IFolderFolder later. */
        if (!agent->_archiveLink.NonOpen_ErrorInfo.IsThereErrorOrWarning())
            return res;
    }

    agent->_progress_for_Open = progress;
    agent->_progress_ArchiveOpenCallback_for_Open = openArchiveCallback;
    {
        HRESULT hres = E_OUTOFMEMORY;
        // IInFolderArchive::BindToRootFolder() doesn't raise exceptions.
        // so try/catch is optional
        try {
            hres = archive->BindToRootFolder(resultFolder);
        } catch (...) {
        }
        agent->_progress_for_Open = NULL;
        agent->_progress_ArchiveOpenCallback_for_Open = NULL;
        RINOK(hres)
    }
    return res;
}
