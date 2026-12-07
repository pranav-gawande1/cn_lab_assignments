#include <iostream>
#include <string>
#include <vector>
#include <chrono>
#include <winsock2.h>
#include <ws2tcpip.h>

#pragma comment(lib, "ws2_32.lib")

using namespace std;

const int PORT = 5000;
const int TIMEOUT = 1500; // milliseconds

int main() {
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);

    int choice;
    cout << "\n1. Sender\n2. Receiver\n";
    cout << "Enter your choice: ";
    cin >> choice;

    SOCKET sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);

    if (sock == INVALID_SOCKET) {
        cout << "Socket creation failed!\n";
        WSACleanup();
        return 1;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);

    // ================= RECEIVER =================

    if (choice == 2) {
        int total, windowSize, dropSeq;

        cout << "Enter total number of frames: ";
        cin >> total;

        cout << "Enter receiver window size: ";
        cin >> windowSize;

        cout << "Enter frame number to drop once (-1 for none): ";
        cin >> dropSeq;

        addr.sin_addr.s_addr = INADDR_ANY;

        if (bind(sock, (sockaddr*)&addr, sizeof(addr))
            == SOCKET_ERROR) {
            cout << "Bind failed!\n";
            closesocket(sock);
            WSACleanup();
            return 1;
        }

        vector<string> buffer(total);
        vector<bool> received(total, false);

        int base = 0;
        bool dropped = false;

        cout << "\nReceiver started. Waiting for frames...\n";

        while (base < total) {
            char msg[1024] = {};

            sockaddr_in senderAddr{};
            int senderLen = sizeof(senderAddr);

            int bytes = recvfrom(
                sock, msg, sizeof(msg) - 1, 0,
                (sockaddr*)&senderAddr, &senderLen
            );

            if (bytes == SOCKET_ERROR)
                continue;

            string data(msg);

            if (data.rfind("DATA|", 0) != 0)
                continue;

            size_t pos = data.find('|', 5);
            if (pos == string::npos)
                continue;

            int seq = stoi(data.substr(5, pos - 5));
            string payload = data.substr(pos + 1);

            cout << "\nReceived frame: " << seq << endl;

            // Simulate loss of the first transmission
            // of the selected frame.
            if (seq == dropSeq && !dropped) {
                dropped = true;
                cout << "Simulated loss of frame "
                     << seq << ". No ACK sent.\n";
                continue;
            }

            // Accept frames inside receiver window
            if (seq >= base && seq < base + windowSize
                && seq < total) {

                if (!received[seq]) {
                    received[seq] = true;
                    buffer[seq] = payload;

                    cout << "Frame " << seq
                         << " buffered successfully.\n";
                }
            }
            else if (seq >= base) {
                cout << "Frame outside receiver window.\n";
                continue;
            }

            // Send individual ACK
            string ack = "ACK|" + to_string(seq);

            sendto(
                sock, ack.c_str(), (int)ack.size(), 0,
                (sockaddr*)&senderAddr, senderLen
            );

            cout << "ACK sent for frame " << seq << endl;

            // Deliver consecutive frames in order
            while (base < total && received[base]) {
                cout << "Delivered: "
                     << buffer[base] << endl;
                base++;
            }
        }

        cout << "\nAll frames received successfully!\n";
    }

    // ================= SENDER =================

    else if (choice == 1) {
        int total, windowSize;
        string receiverIP;

        cout << "Enter receiver IP address: ";
        cin >> receiverIP;

        cout << "Enter total number of frames: ";
        cin >> total;

        cout << "Enter sender window size: ";
        cin >> windowSize;

        if (total <= 0 || windowSize <= 0 ||
            windowSize > 127) {
            cout << "Invalid input!\n";
            closesocket(sock);
            WSACleanup();
            return 1;
        }

        addr.sin_addr.s_addr = inet_addr(receiverIP.c_str());

        if (addr.sin_addr.s_addr == INADDR_NONE &&
            receiverIP != "255.255.255.255") {

            cout << "Invalid IP address!\n";

            closesocket(sock);
            WSACleanup();
            return 1;
        }

        vector<bool> acked(total, false);
        vector<bool> sent(total, false);

        vector<chrono::steady_clock::time_point>
            sentTime(total);

        int base = 0;
        int nextSeq = 0;

        cout << "\nSender started...\n";

        while (base < total) {

            // Send frames within sender window
            while (nextSeq < total &&
                   nextSeq < base + windowSize) {

                string payload = "Frame_" +
                                 to_string(nextSeq);

                string packet = "DATA|" +
                                to_string(nextSeq) +
                                "|" + payload;

                sendto(
                    sock, packet.c_str(),
                    (int)packet.size(), 0,
                    (sockaddr*)&addr, sizeof(addr)
                );

                sent[nextSeq] = true;
                sentTime[nextSeq] =
                    chrono::steady_clock::now();

                cout << "Sent frame: "
                     << nextSeq << endl;

                nextSeq++;
            }

            // Wait for ACK using select()
            fd_set readSet;
            FD_ZERO(&readSet);
            FD_SET(sock, &readSet);

            timeval tv{};
            tv.tv_sec = 0;
            tv.tv_usec = 200000;

            int ready = select(
                0, &readSet, nullptr, nullptr, &tv
            );

            if (ready > 0 && FD_ISSET(sock, &readSet)) {

                char msg[1024] = {};

                sockaddr_in from{};
                int fromLen = sizeof(from);

                int bytes = recvfrom(
                    sock, msg, sizeof(msg) - 1, 0,
                    (sockaddr*)&from, &fromLen
                );

                if (bytes != SOCKET_ERROR) {
                    string ack(msg);

                    if (ack.rfind("ACK|", 0) == 0) {
                        int seq = stoi(ack.substr(4));

                        if (seq >= 0 && seq < total &&
                            sent[seq] && !acked[seq]) {

                            acked[seq] = true;

                            cout << "ACK received for frame "
                                 << seq << endl;
                        }
                    }
                }
            }

            // Retransmit ONLY timed-out frames
            auto now = chrono::steady_clock::now();

            for (int i = base;
                 i < nextSeq; i++) {

                if (sent[i] && !acked[i]) {

                    auto elapsed =
                        chrono::duration_cast<
                            chrono::milliseconds
                        >(now - sentTime[i]).count();

                    if (elapsed >= TIMEOUT) {

                        string payload = "Frame_" +
                                         to_string(i);

                        string packet = "DATA|" +
                                        to_string(i) +
                                        "|" + payload;

                        sendto(
                            sock, packet.c_str(),
                            (int)packet.size(), 0,
                            (sockaddr*)&addr,
                            sizeof(addr)
                        );

                        sentTime[i] =
                            chrono::steady_clock::now();

                        cout << "Timeout! Retransmitting "
                             << "only frame " << i << endl;
                    }
                }
            }

            // Slide sender window
            while (base < total && acked[base]) {
                base++;
            }
        }

        cout << "\nAll frames acknowledged successfully!\n";
    }

    else {
        cout << "Invalid choice!\n";
    }

    closesocket(sock);
    WSACleanup();

    return 0;
}