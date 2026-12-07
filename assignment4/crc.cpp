#include <iostream>
#include <string>
#include <vector>
#include <cstdint>
#include <winsock2.h>
#include <ws2tcpip.h>

#pragma comment(lib, "ws2_32.lib")

using namespace std;

const int PORT = 5000;

// Calculate CRC-8 using polynomial 0x07
uint8_t calculateCRC(const vector<uint8_t>& data) {
    uint8_t crc = 0x00;

    for (uint8_t byte : data) {
        crc ^= byte;

        for (int i = 0; i < 8; i++) {
            if (crc & 0x80)
                crc = (crc << 1) ^ 0x07;
            else
                crc <<= 1;
        }
    }

    return crc;
}

// Send all bytes reliably
bool sendAll(SOCKET sock, const char* data, int length) {
    int sent = 0;

    while (sent < length) {
        int n = send(sock, data + sent, length - sent, 0);
        if (n == SOCKET_ERROR || n == 0)
            return false;
        sent += n;
    }

    return true;
}

// Receive all bytes reliably
bool recvAll(SOCKET sock, char* data, int length) {
    int received = 0;

    while (received < length) {
        int n = recv(sock, data + received,
                     length - received, 0);

        if (n <= 0)
            return false;

        received += n;
    }

    return true;
}

// Sender
void sender() {
    SOCKET sock = socket(AF_INET, SOCK_STREAM, 0);

    sockaddr_in server{};
    server.sin_family = AF_INET;
    server.sin_port = htons(PORT);
    server.sin_addr.s_addr = inet_addr("127.0.0.1");
    
    if (connect(sock, (sockaddr*)&server,
                sizeof(server)) == SOCKET_ERROR) {
        cout << "Connection failed!\n";
        closesocket(sock);
        return;
    }

    string message;
    cout << "Enter message: ";
    getline(cin, message);

    vector<uint8_t> data(message.begin(), message.end());

    uint8_t crc = calculateCRC(data);

    cout << "Calculated CRC: "
         << hex << (int)crc << dec << endl;

    char choice;
    cout << "Introduce transmission error? (y/n): ";
    cin >> choice;

    // Simulate an error after CRC calculation
    if (choice == 'y' || choice == 'Y') {
        if (!data.empty())
            data[0] ^= 1;
        cout << "Error introduced in transmitted data!\n";
    }

    // Send message length
    uint32_t length = htonl((uint32_t)data.size());

    bool success =
        sendAll(sock, (char*)&length, sizeof(length));

    // Send message followed by CRC
    if (success && !data.empty()) {
        success = sendAll(sock,
                          (char*)data.data(),
                          (int)data.size());
    }

    if (success)
        success = sendAll(sock, (char*)&crc, 1);

    if (success)
        cout << "Packet sent successfully!\n";
    else
        cout << "Transmission failed!\n";

    closesocket(sock);
}

// Receiver
void receiver() {
    SOCKET serverSock = socket(AF_INET, SOCK_STREAM, 0);

    sockaddr_in server{};
    server.sin_family = AF_INET;
    server.sin_port = htons(PORT);
    server.sin_addr.s_addr = INADDR_ANY;

    if (bind(serverSock, (sockaddr*)&server,
             sizeof(server)) == SOCKET_ERROR) {
        cout << "Bind failed!\n";
        closesocket(serverSock);
        return;
    }

    listen(serverSock, 1);

    cout << "Waiting for sender...\n";

    SOCKET client = accept(serverSock, NULL, NULL);

    if (client == INVALID_SOCKET) {
        cout << "Connection failed!\n";
        closesocket(serverSock);
        return;
    }

    cout << "Sender connected!\n";

    uint32_t networkLength;

    if (!recvAll(client, (char*)&networkLength,
                 sizeof(networkLength))) {
        cout << "Failed to receive length!\n";
        closesocket(client);
        closesocket(serverSock);
        return;
    }

    uint32_t length = ntohl(networkLength);

    if (length > 4096) {
        cout << "Invalid packet length!\n";
        closesocket(client);
        closesocket(serverSock);
        return;
    }

    vector<uint8_t> data(length);
    uint8_t receivedCRC;

    bool success = true;

    if (length > 0)
        success = recvAll(client, (char*)data.data(), length);

    if (success)
        success = recvAll(client, (char*)&receivedCRC, 1);

    if (!success) {
        cout << "Incomplete packet received!\n";
    } else {
        uint8_t calculatedCRC = calculateCRC(data);

        cout << "\nReceived Message: "
             << string(data.begin(), data.end()) << endl;

        cout << "Received CRC: "
             << hex << (int)receivedCRC << endl;

        cout << "Calculated CRC: "
             << (int)calculatedCRC << dec << endl;

        if (receivedCRC == calculatedCRC)
            cout << "\nResult: No error detected!\n";
        else
            cout << "\nResult: Transmission error detected!\n";
    }

    closesocket(client);
    closesocket(serverSock);
}

int main() {
    WSADATA wsa;

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cout << "Winsock initialization failed!\n";
        return 1;
    }

    int choice;

    cout << "===== CRC ERROR DETECTION =====\n";
    cout << "1. Sender\n";
    cout << "2. Receiver\n";
    cout << "Enter choice: ";
    cin >> choice;
    cin.ignore();

    if (choice == 1)
        sender();
    else if (choice == 2)
        receiver();
    else
        cout << "Invalid choice!\n";

    WSACleanup();
    return 0;
}