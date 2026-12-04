#include "../include/opendeck-thumbnail-http.h"

#include <windows.h>
#include <winhttp.h>

namespace {
struct InternetHandle {
    HINTERNET value{};
    ~InternetHandle() { if (value) WinHttpCloseHandle(value); }
};
}

namespace opendeck {

bool refreshSelectedClipThumbnail(std::uint16_t port) noexcept {
    if (port == 0) return false;

    InternetHandle session{WinHttpOpen(L"OpenDeck", WINHTTP_ACCESS_TYPE_NO_PROXY,
                                       WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)};
    if (!session.value) return false;
    WinHttpSetTimeouts(session.value, 200, 200, 300, 300);

    InternetHandle connection{WinHttpConnect(session.value, L"127.0.0.1", port, 0)};
    if (!connection.value) return false;

    InternetHandle request{WinHttpOpenRequest(connection.value, L"POST", thumbnailUpdatePath,
                                              nullptr, WINHTTP_NO_REFERER,
                                              WINHTTP_DEFAULT_ACCEPT_TYPES, 0)};
    if (!request.value) return false;

    if (!WinHttpSendRequest(request.value, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request.value, nullptr)) {
        return false;
    }

    DWORD status = 0;
    DWORD statusSize = sizeof(status);
    if (!WinHttpQueryHeaders(request.value,
                             WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize,
                             WINHTTP_NO_HEADER_INDEX)) {
        return false;
    }
    return status >= 200 && status < 300;
}

}
