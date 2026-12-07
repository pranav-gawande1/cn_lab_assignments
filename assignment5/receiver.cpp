
#include <iostream>
#include <string>
#include <cstring>
#include <winsock2.h>
#include <ws2tcpip.h>

#pragma comment(lib, "ws2_32.lib")

using namespace std;

int main() {
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);

    SOCKET clientSocket = socket(
        AF_INET, SOCK_DGRAM, IPPROTO_UDP
    );

    sockaddr_in serverAddr{};

    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(5000);

    // Use 127.0.0.1 for same-computer testing
    serverAddr.sin_addr.s_addr = inet_addr("127.0.0.1");

    int seq = 0;

    string messages[5] = {
        "Hello",
        "Computer Networks",
        "One Bit ARQ",
        "Sliding Window",
        "Successful Transmission"
    };

    for (int i = 0; i < 5; i++) {

        string frame = "DATA|" + to_string(seq)
                       + "|" + messages[i];

        bool acknowledged = false;

        while (!acknowledged) {

            cout << "\nSending: " << frame << endl;

            sendto(
                clientSocket,
                frame.c_str(),
                frame.length(),
                0,
                (sockaddr*)&serverAddr,
                sizeof(serverAddr)
            );

            // Wait for ACK with 2-second timeout
            fd_set readfds;
            FD_ZERO(&readfds);
            FD_SET(clientSocket, &readfds);

            timeval timeout{};
            timeout.tv_sec = 2;
            timeout.tv_usec = 0;

            int result = select(
                0,
                &readfds,
                NULL,
                NULL,
                &timeout
            );

            if (result > 0) {

                char buffer[1024] = {0};

                sockaddr_in fromAddr{};
                int fromLen = sizeof(fromAddr);

                int bytes = recvfrom(
                    clientSocket,
                    buffer,
                    sizeof(buffer) - 1,
                    0,
                    (sockaddr*)&fromAddr,
                    &fromLen
                );

                if (bytes == SOCKET_ERROR)
                    continue;

                buffer[bytes] = '\0';

                string expectedAck =
                    "ACK|" + to_string(seq);

                if (string(buffer) == expectedAck) {
                    cout << "Received: " << buffer << endl;
                    cout << "Frame acknowledged!\n";

                    acknowledged = true;
                }
                else {
                    cout << "Unexpected ACK: "
                         << buffer << endl;
                }
            }
            else if (result == 0) {
                cout << "ACK timeout! Retransmitting...\n";
            }
            else {
                cout << "Select error.\n";
            }
        }

        // Alternate sequence number
        seq = 1 - seq;
    }

    cout << "\nAll frames transmitted successfully.\n";

    closesocket(clientSocket);
    WSACleanup();

    return 0;
}