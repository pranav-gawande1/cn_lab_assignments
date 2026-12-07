#include <iostream>
#include <vector>
#include <string>
#include <winsock2.h>
#include <ws2tcpip.h>

#pragma comment(lib, "ws2_32.lib")
#define _WIN32_WINNT 0x0600

using namespace std;

// Generate Hamming Code
string encodeHamming(string data) {


    int m = data.length();
    int r = 4;
    int n = m + r;

    vector<int> bits(n + 1, 0);

    // Insert data bits into non-parity positions
    int j = 0;

    for (int i = 1; i <= n; i++) {

        if ((i & (i - 1)) != 0) {
            bits[i] = data[j++] - '0';
        }
    }

    // Calculate parity bits using even parity
    for (int p : {1, 2, 4, 8}) {

        int parity = 0;

        for (int i = 1; i <= n; i++) {

            if (i & p) {
                parity ^= bits[i];
            }
        }

        bits[p] = parity;
    }

    // Convert codeword to string
    string code = "";

    for (int i = 1; i <= n; i++) {
        code += char('0' + bits[i]);
    }

    return code;
}

int main() {

    string ip, message;
    int width;

    cout << "Enter Receiver IP Address: ";
    cin >> ip;

    cin.ignore();

    cout << "Enter Message: ";
    getline(cin, message);

    cout << "Enter ASCII width (7 or 8): ";
    cin >> width;

    if (width != 7 && width != 8) {
        cout << "Invalid ASCII width!\n";
        return 1;
    }

    // Validate ASCII range
    for (unsigned char ch : message) {

        if (ch >= (1 << width)) {
            cout << "Character outside selected ASCII range!\n";
            return 1;
        }
    }

    vector<string> codes;

    cout << "\nGenerated Hamming Codes:\n";

    // Convert each character into Hamming Code
    for (unsigned char ch : message) {

        string binary = "";

        for (int i = width - 1; i >= 0; i--) {
            binary += char('0' + ((ch >> i) & 1));
        }

        string code = encodeHamming(binary);

        codes.push_back(code);

        cout << code << " ";
    }

    cout << "\n\nIntroduce an error?\n";
    cout << "Enter bit position (1 to "
         << width + 4 << ") or 0 for no error: ";

    int errorPosition;
    cin >> errorPosition;

    if (errorPosition < 0 ||
        errorPosition > width + 4) {

        cout << "Invalid error position!\n";
        return 1;
    }

    // Introduce one error in the first codeword
    if (errorPosition != 0 && !codes.empty()) {

        int index = errorPosition - 1;

        codes[0][index] =
            (codes[0][index] == '0') ? '1' : '0';

        cout << "\nError introduced in first codeword!\n";
    }

    // Prepare packet
    string packet = to_string(width) + "|";

    for (string code : codes) {
        packet += code + " ";
    }

    // Initialize Winsock
    WSADATA wsa;

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cout << "Winsock initialization failed!\n";
        return 1;
    }

    SOCKET clientSocket = socket(
        AF_INET, SOCK_DGRAM, IPPROTO_UDP
    );

    if (clientSocket == INVALID_SOCKET) {
        cout << "Socket creation failed!\n";
        WSACleanup();
        return 1;
    }

    sockaddr_in receiverAddr{};

    receiverAddr.sin_family = AF_INET;
    receiverAddr.sin_port = htons(5000);

    unsigned long address = inet_addr(ip.c_str());

    if (address == INADDR_NONE) {

        cout << "Invalid IP address!\n";

        closesocket(clientSocket);
        WSACleanup();

        return 1;
    }

    receiverAddr.sin_addr.s_addr = address;

    int sent = sendto(
        clientSocket,
        packet.c_str(),
        (int)packet.length(),
        0,
        (sockaddr*)&receiverAddr,
        sizeof(receiverAddr)
    );

    if (sent == SOCKET_ERROR) {
        cout << "Transmission failed!\n";
    }
    else {
        cout << "\nEncoded data sent successfully!\n";
        cout << "UDP Destination Port: 5000\n";
        cout << "Packet Data: " << packet << endl;
    }

    closesocket(clientSocket);
    WSACleanup();

    return 0;
}