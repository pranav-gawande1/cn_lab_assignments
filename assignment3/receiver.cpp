#include <iostream>
#include <vector>
#include <string>
#include <sstream>
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif
#include <winsock2.h>
#include <ws2tcpip.h>

#pragma comment(lib, "ws2_32.lib")

using namespace std;

// Decode Hamming code and correct single-bit error
string decodeHamming(string code) {

    int n = code.length();

    // Use 1-based indexing
    vector<int> bits(n + 1, 0);

    for (int i = 1; i <= n; i++) {
        bits[i] = code[i - 1] - '0';
    }

    int syndrome = 0;

    // Check all parity bits
    for (int p : {1, 2, 4, 8}) {

        if (p > n) continue;

        int parity = 0;

        for (int i = 1; i <= n; i++) {
            if (i & p) {
                parity ^= bits[i];
            }
        }

        if (parity != 0) {
            syndrome += p;
        }
    }

    // Detect and correct error
    if (syndrome != 0) {

        if (syndrome > n) {
            cout << "Invalid syndrome. Cannot correct.\n";
            return "";
        }

        cout << "Error detected at position: "
             << syndrome << endl;

        bits[syndrome] ^= 1;

        cout << "Error corrected successfully!\n";
    }
    else {
        cout << "No error detected.\n";
    }

    // Extract original data bits
    string data = "";

    for (int i = 1; i <= n; i++) {

        if ((i & (i - 1)) != 0) {
            data += char('0' + bits[i]);
        }
    }

    return data;
}

int main() {

    WSADATA wsa;

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cout << "Winsock initialization failed!\n";
        return 1;
    }

    SOCKET serverSocket = socket(
        AF_INET, SOCK_DGRAM, IPPROTO_UDP
    );

    if (serverSocket == INVALID_SOCKET) {
        cout << "Socket creation failed!\n";
        WSACleanup();
        return 1;
    }

    sockaddr_in serverAddr{};

    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(5000);
    serverAddr.sin_addr.s_addr = INADDR_ANY;

    if (bind(serverSocket,
             (sockaddr*)&serverAddr,
             sizeof(serverAddr)) == SOCKET_ERROR) {

        cout << "Binding failed! Port may be in use.\n";
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

    cout << "Receiver started successfully!\n";
    cout << "Waiting for incoming packets...\n";

    char buffer[65536];

    sockaddr_in clientAddr{};
    int clientLen = sizeof(clientAddr);

    int bytesReceived = recvfrom(
        serverSocket,
        buffer,
        sizeof(buffer),
        0,
        (sockaddr*)&clientAddr,
        &clientLen
    );

    if (bytesReceived == SOCKET_ERROR) {
        cout << "Data reception failed!\n";
    }
    else {

        string received(
            buffer, bytesReceived
        );

        cout << "\nPacket received successfully!\n";

        cout << "Sender IP: "
            << inet_ntoa(clientAddr.sin_addr)
            << endl;

        // Read ASCII width and encoded data
        size_t separator = received.find('|');

        if (separator == string::npos) {
            cout << "Invalid packet format!\n";
        }
        else {

            int width = stoi(received.substr(0, separator));

            if (width != 7 && width != 8) {
                cout << "Invalid ASCII width!\n";
            }
            else {

                string encoded = received.substr(separator + 1);

                stringstream ss(encoded);
                string code;

                string originalMessage = "";
                int expectedLength = width + 4;

                cout << "\nReceived Hamming Codes:\n";

                while (ss >> code) {

                    cout << "\nCodeword: " << code << endl;

                    if ((int)code.length() != expectedLength ||
                        code.find_first_not_of("01") != string::npos) {

                        cout << "Invalid codeword!\n";
                        originalMessage = "";
                        break;
                    }

                    string data = decodeHamming(code);

                    if ((int)data.length() != width) {
                        originalMessage = "";
                        break;
                    }

                    int asciiValue = stoi(data, nullptr, 2);

                    if (asciiValue >= (1 << width)) {
                        cout << "Invalid ASCII value!\n";
                        originalMessage = "";
                        break;
                    }

                    originalMessage += char(asciiValue);
                }

                cout << "\n--------------------------------\n";
                cout << "Recovered Message: "
                     << originalMessage << endl;
                cout << "--------------------------------\n";
            }
        }
    }

    closesocket(serverSocket);
    WSACleanup();

    return 0;
}
