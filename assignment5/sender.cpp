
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

    SOCKET serverSocket = socket(
        AF_INET, SOCK_DGRAM, IPPROTO_UDP
    );

    sockaddr_in serverAddr{}, clientAddr{};

    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(5000);
    serverAddr.sin_addr.s_addr = INADDR_ANY;

    bind(serverSocket,
         (sockaddr*)&serverAddr,
         sizeof(serverAddr));

    cout << "Receiver started. Waiting for frames...\n";

    int expectedSeq = 0;
    int receivedCount = 0;
    bool dropFirstAck = true;

    while (receivedCount < 5) {
        char buffer[1024] = {0};

        int clientLen = sizeof(clientAddr);

        int bytes = recvfrom(
            serverSocket,
            buffer,
            sizeof(buffer) - 1,
            0,
            (sockaddr*)&clientAddr,
            &clientLen
        );

        if (bytes == SOCKET_ERROR)
            continue;

        buffer[bytes] = '\0';

        int seq;
        char message[900] = {0};

        if (sscanf(buffer, "DATA|%d|%899[^\n]",
                   &seq, message) != 2)
            continue;

        cout << "\nFrame received: " << buffer << endl;

        if (seq == expectedSeq) {
            cout << "New frame accepted.\n";
            cout << "Data: " << message << endl;

            receivedCount++;
            expectedSeq = 1 - expectedSeq;
        }
        else {
            cout << "Duplicate frame detected. "
                 << "Discarding duplicate data.\n";
        }

        // Simulate loss of the first ACK
        if (dropFirstAck) {
            cout << "Simulating ACK loss!\n";
            dropFirstAck = false;
            continue;
        }

        string ack = "ACK|" + to_string(seq);

        sendto(
            serverSocket,
            ack.c_str(),
            ack.length(),
            0,
            (sockaddr*)&clientAddr,
            clientLen
        );

        cout << "Sent: " << ack << endl;
    }

    cout << "\nAll frames received successfully.\n";

    closesocket(serverSocket);
    WSACleanup();

    return 0;
}