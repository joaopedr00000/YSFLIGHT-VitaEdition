// Vita process-local clipboard. No system-wide clipboard service is assumed.
#include <ysclass.h>
#include <fsguiclipboard.h>
namespace { YsString clipboard; }
YSRESULT FsGuiCopyStringToClipBoard(const YsString &str)
{
    clipboard=str;
    return YSOK;
}
YSRESULT FsGuiCopyStringFromClipBoard(YsString &str)
{
    str=clipboard;
    return YSOK;
}
