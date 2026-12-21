// Password callback GUID definitions shared by format modules.
// clang-format off
#include "Common/MyWindows.h"
// IUnknown is initialized by the shared module entrypoint; initialize only the
// password interfaces here, using upstream's INITGUID protocol.
#define INITGUID
#include "7zip/IPassword.h"
// clang-format on
