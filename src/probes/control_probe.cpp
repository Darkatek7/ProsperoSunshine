// SPDX-License-Identifier: GPL-3.0-only
// Sends one line to the host's local control socket and keeps the answer, for console tests of commands that only
// answer on the console itself (DATALOCATION, for one). The line comes from /data/prosperosunshine/control_probe.txt,
// the answer, until the socket stays quiet for a second, goes to control_probe.answer next to it and to the kernel log.
#include "control/listener_watch.hpp"
#include <cstdio>
#include <string>
extern "C" {
#include <ps5/klog.h>
}

int main() {
    constexpr const char *folder = "/data/prosperosunshine/";
    std::string line;
    if (FILE *in = std::fopen((std::string(folder) + "control_probe.txt").c_str(), "r")) {
        char buffer[512] = {};
        if (std::fgets(buffer, sizeof buffer, in)) line = buffer;
        std::fclose(in);
    }
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back();
    if (line.empty()) {
        klog_printf("ProsperoSunshine: control_probe has no control_probe.txt\n");
        return 1;
    }
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    const sockaddr_in addr = prospero::loopback_address(47995);
    if (fd < 0 || connect(fd, reinterpret_cast<const sockaddr *>(&addr), sizeof addr) != 0) {
        klog_printf("ProsperoSunshine: control_probe cannot reach the control socket\n");
        return 1;
    }
    line += '\n';
    send(fd, line.data(), line.size(), 0);
    timeval wait{5, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof wait);
    std::string answer;
    char chunk[1024];
    for (;;) {
        const auto n = recv(fd, chunk, sizeof chunk, 0);
        if (n <= 0) break;
        answer.append(chunk, static_cast<std::size_t>(n));
        wait = {1, 0};  // the rest of a list comes right after its first line
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof wait);
    }
    close(fd);
    if (FILE *out = std::fopen((std::string(folder) + "control_probe.answer").c_str(), "w")) {
        std::fputs(answer.c_str(), out);
        std::fclose(out);
    }
    klog_printf("ProsperoSunshine: control_probe answer: %s\n", answer.c_str());
    return 0;
}
