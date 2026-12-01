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

static bool loginWithPassword(SOCKET socket, const std::string& username) {
    for (;;) {
        std::string password;
        std::cout << "Введите пароль: ";
        if (!std::getline(std::cin, password)) return false;
        if (password.empty()) continue;

        std::string request = username + ":" + password + "\n";
        if (request.size() > 4096) {
            std::cerr << "Слишком длинное имя или пароль.\n";
            return false;
        }

        int sent = 0;
        const int size = static_cast<int>(request.size());
        while (sent < size) {
            int count = send(socket, request.data() + sent, size - sent, 0);
            if (count <= 0) {
                std::cerr << "Не удалось отправить данные для входа.\n";
                return false;
            }
            sent += count;
        }

        char status;
        if (recv(socket, &status, 1, 0) != 1) {
            std::cerr << "Соединение прервалось во время входа.\n";
            return false;
        }
        if (status == '+') {
            std::cout << "Вы вошли в аккаунт!\n";
            return true;
        }
        if (status == 'P') {
            std::cout << "Неверный пароль! Попробуйте ещё раз.\n";
            continue;
        }
        if (status == 'U') {
            std::cout << "Имя свободно. Создать аккаунт «" << username
                      << "» с введённым паролем? (1 — да, Enter — отмена): ";
            std::string choice;
            if (!std::getline(std::cin, choice) || choice != "1") return false;
            if (send(socket, "R", 1, 0) != 1 || recv(socket, &status, 1, 0) != 1) {
                std::cerr << "Соединение прервалось во время регистрации.\n";
                return false;
            }
            if (status == '+') {
                std::cout << "Аккаунт создан. Вы вошли в чат!\n";
                return true;
            }
            std::cerr << "Не удалось создать аккаунт.\n";
        } else {
            std::cerr << "Не удалось выполнить вход.\n";
        }
        return false;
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
        if (username.find(':') != std::string::npos) {
            std::cout << "Двоеточие в имени использовать нельзя.\n";
            username.clear();
        }
    } while (username.empty());

    if (!loginWithPassword(listenSocket, username)) {
        closesocket(listenSocket);
        WSACleanup();
        return 1;
    }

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
