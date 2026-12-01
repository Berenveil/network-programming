#pragma comment(lib, "ws2_32.lib")

#include <iostream>
#include <WinSock2.h>
#include <ws2tcpip.h>
#include <string>
#include <thread>

#define PORT 8080

void RecieveLoop(SOCKET connectSocket) {
    char messageBuffer[4096];

    while (true) {
        int bytesReceived = recv(connectSocket, messageBuffer,
                                 sizeof(messageBuffer) - 1, 0);

        if (bytesReceived > 0) {
            messageBuffer[bytesReceived] = '\0';
            std::cout << "Ответ от сервера: " << messageBuffer << std::endl;
        }
        else if (bytesReceived == 0) {
            std::cout << "Соединение закрыто на стороне сервера" << std::endl;
            break;
        }
        else {
            std::cerr << "recv failed: " << WSAGetLastError() << std::endl;
            break;
        }
    }
}

int main() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    WSADATA wsaData;
    int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (result != 0) {
        std::cout << "Winsock Failed: " << result << std::endl;
        return 1;
    }

    SOCKET listenSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listenSocket == INVALID_SOCKET) {
        std::cout << "create socket failed: " << WSAGetLastError() << std::endl;
        WSACleanup();
        return 1;
    }

    sockaddr_in clienInfo{};
    clienInfo.sin_family = AF_INET;
    clienInfo.sin_port = htons(PORT);
    inet_pton(AF_INET, "192.168.0.158", &clienInfo.sin_addr);

    result = connect(listenSocket, (sockaddr*)&clienInfo, sizeof(clienInfo));
    if (result == SOCKET_ERROR) {
        std::cerr << "connect failed: " << WSAGetLastError() << std::endl;
        closesocket(listenSocket);
        WSACleanup();
        return 1;
    }

    std::string username;
    do {
        std::cout << "Введите имя: ";
        if (!std::getline(std::cin, username)) {
            closesocket(listenSocket);
            WSACleanup();
            return 1;
        }
    } while (username.empty());

    std::string password;
    do {
        std::cout << "Введите пароль: ";
        if (!std::getline(std::cin, password)) {
            closesocket(listenSocket);
            WSACleanup();
            return 1;
        }
    } while (password.empty());

    std::string userInfo = username + ":" + password;
    int userInfoSend = send(listenSocket, userInfo.c_str(),
                            static_cast<int>(userInfo.size()), 0);

    if (userInfoSend == SOCKET_ERROR) {
        std::cerr << "send failed: " << WSAGetLastError() << std::endl;
        closesocket(listenSocket);
        WSACleanup();
        return 1;
    }

    char responceBuffer[4096];
    int bytesRecieved = recv(listenSocket, responceBuffer,
                             sizeof(responceBuffer) - 1, 0);

    if (bytesRecieved <= 0) {
        if (bytesRecieved == SOCKET_ERROR) {
            std::cerr << "recv failed: " << WSAGetLastError() << std::endl;
        }
        else {
            std::cout << "Сервер закрыл соединение" << std::endl;
        }

        closesocket(listenSocket);
        WSACleanup();
        return 1;
    }

    responceBuffer[bytesRecieved] = '\0';
    std::cout << responceBuffer << std::endl;

    std::thread recieveLoop(RecieveLoop, listenSocket);

    std::string message;
    std::cout << "Введите сообщение: ";
    while (std::getline(std::cin, message)) {
        if (message == "exit") {
            break;
        }

        int resultSend = send(listenSocket, message.c_str(),
                              static_cast<int>(message.size()), 0);

        if (resultSend == SOCKET_ERROR) {
            std::cerr << "send failed: " << WSAGetLastError() << std::endl;
            break;
        }
    }

    shutdown(listenSocket, SD_BOTH);
    recieveLoop.join();
    closesocket(listenSocket);
    WSACleanup();
    return 0;
}
