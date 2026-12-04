#pragma once
#include <windows.h>

struct OpenDeckSessionState {
    LONG requestedPage;
    LONG currentPage;
    LONG outputWidth;
    LONG outputHeight;
    LONG sizeMode;
    LONG zoomPermille;
    LONG scrollMicros;
};
