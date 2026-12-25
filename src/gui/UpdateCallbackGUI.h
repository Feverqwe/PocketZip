// Adapted from 7-Zip 0766b733fe3e06dd2a7f9a3cfbf2108ac73abd17.
// Igor Pavlov, LGPL-2.1-or-later; see third_party/7zip/License.txt.
// UpdateCallbackGUI.h

#ifndef ZIP7_INC_UPDATE_CALLBACK_GUI_H
#define ZIP7_INC_UPDATE_CALLBACK_GUI_H

#include "archive/callbacks/ArchiveOpenCallback.h"
#include "archive/operations/Update.h"

#include "gui/UpdateCallbackGUI2.h"

class CUpdateCallbackGUI Z7_final : public IOpenCallbackUI,
                                    public IUpdateCallbackUI2,
                                    public CUpdateCallbackGUI2 {
    Z7_IFACE_IMP(IOpenCallbackUI)
    Z7_IFACE_IMP(IUpdateCallbackUI)
    Z7_IFACE_IMP(IDirItemsCallback)
    Z7_IFACE_IMP(IUpdateCallbackUI2)
    void RecordFileError(const FString &path, DWORD systemError);

  public:
    bool AskPassword;
    FStringVector FailedFiles;

    CUpdateCallbackGUI() : AskPassword(false) {}
    void Init();
};

#endif
