#include <iostream>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <cstring>
#include <cstdlib>

#pragma comment(lib, "ws2_32.lib")

using namespace std;

#define PORT 5000
#define WINDOW_SIZE 4
#define TOTAL_FRAMES 8
#define TIMEOUT 2000

void receiver() {

    SOCKET sock;
    sockaddr_in serverAddr{}, clientAddr{};
    int clientLen = sizeof(clientAddr);

    sock = socket(AF_INET, SOCK_DGRAM, 0);

    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(PORT);
    serverAddr.sin_addr.s_addr = INADDR_ANY;

    bind(sock, (sockaddr*)&serverAddr, sizeof(serverAddr));

    cout << "\nReceiver started. Waiting for frames...\n";

    int expected = 0;
    bool dropped = false;

    char buffer[1024];

    while (true) {

        int bytes = recvfrom(
            sock, buffer, sizeof(buffer) - 1, 0,
            (sockaddr*)&clientAddr, &clientLen
        );

        if (bytes == SOCKET_ERROR)
            continue;

        buffer[bytes] = '\0';

        if (strcmp(buffer, "END") == 0) {
            cout << "\nTransmission completed.\n";
            break;
        }

        int seq;
        sscanf(buffer, "DATA %d", &seq);

        cout << "\nReceived Frame: " << seq;

        // Simulate loss of first transmission of frame 2
        if (seq == 2 && !dropped) {

            cout << " -> Simulated packet loss!";
            dropped = true;
        }

        else if (seq == expected) {

            cout << " -> Accepted";
            expected++;
        }

        else {

            cout << " -> Discarded (Out of order)";
        }

        // Send cumulative ACK
        char ack[100];

        sprintf(ack, "ACK %d", expected - 1);

        sendto(
            sock, ack, strlen(ack), 0,
            (sockaddr*)&clientAddr, clientLen
        );

        cout << "\nSent " << ack << endl;
    }

    closesocket(sock);
}

// ---------------- SENDER ----------------

void sender(const char* ip) {

    SOCKET sock;
    sockaddr_in serverAddr{};

    sock = socket(AF_INET, SOCK_DGRAM, 0);

    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(PORT);
    serverAddr.sin_addr.s_addr = inet_addr(ip);

    int base = 0;
    int nextSeq = 0;

    char buffer[1024];

    cout << "\nSender started.\n";
    cout << "Window Size: " << WINDOW_SIZE << endl;
    cout << "Total Frames: " << TOTAL_FRAMES << endl;

    while (base < TOTAL_FRAMES) {

        // Send frames within the sliding window
        while (nextSeq < base + WINDOW_SIZE &&
               nextSeq < TOTAL_FRAMES) {

            sprintf(buffer, "DATA %d", nextSeq);

            sendto(
                sock, buffer, strlen(buffer), 0,
                (sockaddr*)&serverAddr, sizeof(serverAddr)
            );

            cout << "\nSending Frame: " << nextSeq;

            nextSeq++;
        }

        // Wait for ACK with timeout
        fd_set readSet;
        FD_ZERO(&readSet);
        FD_SET(sock, &readSet);

        timeval timeout{};
        timeout.tv_sec = TIMEOUT / 1000;
        timeout.tv_usec = (TIMEOUT % 1000) * 1000;

        int result = select(
            0, &readSet, NULL, NULL, &timeout
        );

        if (result > 0) {

            sockaddr_in from{};
            int fromLen = sizeof(from);

            int bytes = recvfrom(
                sock, buffer, sizeof(buffer) - 1, 0,
                (sockaddr*)&from, &fromLen
            );

            if (bytes == SOCKET_ERROR)
                continue;

            buffer[bytes] = '\0';

            int ack;
            if (sscanf(buffer, "ACK %d", &ack) != 1)
                continue;

            cout << "\nReceived ACK: " << ack;

            // Process cumulative ACK
            if (ack >= base && ack < nextSeq) {

                base = ack + 1;

                cout << "\nSliding Window Updated.";
                cout << "\nNew Base: " << base << endl;
            }
        }

        else if (result == 0) {

            // Timeout: Go Back N
            cout << "\n\nTIMEOUT OCCURRED!";
            cout << "\nRetransmitting unacknowledged frames...\n";

            for (int i = base; i < nextSeq; i++) {

                sprintf(buffer, "DATA %d", i);

                sendto(
                    sock, buffer, strlen(buffer), 0,
                    (sockaddr*)&serverAddr, sizeof(serverAddr)
                );

                cout << "Retransmitting Frame: "
                     << i << endl;
            }
        }
    }

    // Notify receiver that transmission is complete
    strcpy(buffer, "END");

    sendto(
        sock, buffer, strlen(buffer), 0,
        (sockaddr*)&serverAddr, sizeof(serverAddr)
    );

    cout << "\nAll frames transmitted successfully!";
    cout << "\nTransmission completed.\n";

    closesocket(sock);
}

// ---------------- MAIN ----------------

int main(int argc, char* argv[]) {

    WSADATA wsa;

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cout << "WSAStartup failed!";
        return 1;
    }

    if (argc < 2) {

        cout << "Usage:\n";
        cout << "Receiver: gobackn.exe receiver\n";
        cout << "Sender:   gobackn.exe sender <IP>\n";

        WSACleanup();
        return 1;
    }

    if (strcmp(argv[1], "receiver") == 0) {

        receiver();
    }

    else if (strcmp(argv[1], "sender") == 0 && argc >= 3) {

        sender(argv[2]);
    }

    else {

        cout << "Invalid arguments!";
    }

    WSACleanup();

    return 0;
}