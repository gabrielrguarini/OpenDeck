#include <winsock2.h>
#include <ws2tcpip.h>

#include "../include/opendeck-thumbnail-http.h"
#include "../include/opendeck-thumbnail-refresh.h"

#include <atomic>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

namespace {
void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}

void testRefreshGate() {
    opendeck::ThumbnailRefreshGate gate;
    check(!gate.firstFrameReady(0), "revision zero must not trigger a refresh");

    const auto first = gate.fileOpened();
    check(gate.firstFrameReady(first), "first frame must refresh the opened file");
    check(!gate.firstFrameReady(first), "the same file must refresh only once");

    const auto second = gate.fileOpened();
    check(!gate.firstFrameReady(first), "a stale frame must not refresh after file change");
    check(gate.firstFrameReady(second), "the next file must refresh independently");

    const auto concurrent = gate.fileOpened();
    std::atomic<unsigned> winners{0};
    std::vector<std::thread> workers;
    for (unsigned i = 0; i < 16; ++i) {
        workers.emplace_back([&] {
            if (gate.firstFrameReady(concurrent)) winners.fetch_add(1);
        });
    }
    for (auto& worker : workers) worker.join();
    check(winners.load() == 1, "concurrent first frames must trigger exactly once");
}

struct LocalServerResult {
    bool clientResult{};
    std::string request;
};

LocalServerResult callLocalServer(unsigned status) {
    SOCKET listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    check(listener != INVALID_SOCKET, "create local HTTP test socket");

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = 0;
    check(bind(listener, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == 0,
          "bind local HTTP test socket");
    check(listen(listener, 1) == 0, "listen on local HTTP test socket");

    int addressLength = sizeof(address);
    check(getsockname(listener, reinterpret_cast<sockaddr*>(&address), &addressLength) == 0,
          "read local HTTP test port");

    LocalServerResult result;
    std::thread server([&] {
        SOCKET client = accept(listener, nullptr, nullptr);
        if (client != INVALID_SOCKET) {
            char buffer[4096];
            int count = 0;
            while (result.request.find("\r\n\r\n") == std::string::npos &&
                   (count = recv(client, buffer, sizeof(buffer), 0)) > 0) {
                result.request.append(buffer, static_cast<std::size_t>(count));
            }
            const auto response = std::string("HTTP/1.1 ") + std::to_string(status) +
                (status < 300 ? " OK\r\n" : " Error\r\n") +
                "Content-Length: 0\r\nConnection: close\r\n\r\n";
            send(client, response.data(), static_cast<int>(response.size()), 0);
            closesocket(client);
        }
        closesocket(listener);
    });

    result.clientResult = opendeck::refreshSelectedClipThumbnail(ntohs(address.sin_port));
    server.join();
    return result;
}

void testHttpClient() {
    const auto success = callLocalServer(204);
    check(success.clientResult, "2xx REST response must succeed");
    check(success.request.find("POST /api/v1/composition/clips/selected/thumbnail/update HTTP/1.1") !=
              std::string::npos,
          "client must POST to the selected clip thumbnail endpoint");

    const auto failure = callLocalServer(503);
    check(!failure.clientResult, "non-2xx REST response must fail");
    check(!opendeck::refreshSelectedClipThumbnail(0), "port zero must disable the REST request");
}
}

int main() {
    WSADATA winsock{};
    check(WSAStartup(MAKEWORD(2, 2), &winsock) == 0, "initialize Winsock");
    testRefreshGate();
    testHttpClient();
    WSACleanup();
    std::cout << "All OpenDeck thumbnail tests passed.\n";
    return 0;
}
