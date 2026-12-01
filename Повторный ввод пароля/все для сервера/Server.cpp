#include <winsock2.h>
#include <ws2tcpip.h>
#include "SQLite/sqlite3.h"
#include <cstdio>
#include <iostream>
#include <string>
#include <Windows.h>
#include <thread>
#include <mutex>
#include <list>
#include "DataBase.h"

#pragma comment(lib, "ws2_32.lib")

#define PORT 8080

std::mutex outputMutex;
std::list<SOCKET> clients;

static bool authenticateClient(SOCKET socket, std::string& username) {
    for (;;) {
        std::string request;
        for (;;) {
            char ch;
            if (recv(socket, &ch, 1, 0) != 1) return false;
            if (ch == '\n') break;
            if (request.size() == 4095) return false;
            request += ch;
        }
        const auto pos = request.find(':');
        if (pos == std::string::npos || pos == 0 ||
            pos + 1 == request.size() || request.find('\0') != std::string::npos) {
            return false;
        }

        username = request.substr(0, pos);
        const std::string password = request.substr(pos + 1);
        std::string response;
        int result = checkAuth(username, password, response);
        if (result == SQLITE_NOTFOUND) {
            if (send(socket, "U", 1, 0) != 1) return false;
            char choice;
            if (recv(socket, &choice, 1, 0) != 1 || choice != 'R') return false;
            result = registerUser(username, password, response);
        }

        char status = '-';
        if (result == SQLITE_OK) status = '+';
        else if (result == SQLITE_AUTH) status = 'P';
        if (send(socket, &status, 1, 0) != 1) return false;
        if (status != 'P') return status == '+';
    }
}

void HandleThread(SOCKET clientSocket) {
    std::string username;
    if (!authenticateClient(clientSocket, username)) {
        closesocket(clientSocket);
        return;
    }
    {
        std::lock_guard<std::mutex> lock(outputMutex);
        clients.push_back(clientSocket);
        std::cout << "Клиент: " << username << " подключился\n";
    }

    char buffer[4096];
    int bytesReceived;
    do {
        bytesReceived = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);
        if (bytesReceived > 0) {
            buffer[bytesReceived] = '\0';
            std::lock_guard<std::mutex> lock(outputMutex);
            std::cout << "[" << username << "]: " << buffer << "\n";
            std::fflush(stdout);
            // Отправка ответа
            std::string response = "Получен ответ от сервера: ";
            response +="["+ username+"]"+ buffer;
            for (auto client : clients) {
                if (client == clientSocket) {
                    continue;
                }
                int sendResult = send(client, response.data(), static_cast<int>(response.size()), 0);
                if (sendResult == SOCKET_ERROR) {
                    std::cerr << "Send failed " << WSAGetLastError() << "\n";
                    std::fflush(stdout);
                }
            }
        }
        else if (bytesReceived == 0) {
            std::lock_guard<std::mutex> lock(outputMutex);
            std::cout << "Клиент отключился\n";
            clients.remove(clientSocket);
            closesocket(clientSocket);
        }
        else {
            std::lock_guard<std::mutex> lock(outputMutex);
            std::cout << "Клиент отключился\n";
            clients.remove(clientSocket);
            closesocket(clientSocket);
        }
    } while (bytesReceived > 0);
}

int main() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    // Инициализация Winsock
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "WSAStartup failed\n";
        return 1;
    }

    // Создание сокета
    SOCKET serverSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (serverSocket == INVALID_SOCKET) {
        std::cerr << "Socket creation failed\n";
        WSACleanup();
        return 1;
    }

    // Настройка адреса
    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;  // Слушаем на всех интерфейсах
    serverAddr.sin_port = htons(PORT);

    // Привязка сокета
    if (bind(serverSocket, (sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
        std::cerr << "Bind failed\n";
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

    // Прослушивание
    if (listen(serverSocket, SOMAXCONN) == SOCKET_ERROR) {
        std::cerr << "Listen failed\n";
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

     
    int result = openDB();
    if (result != 0) {
        std::cerr << "create data base ";
        return 0;
    }

    result = createTable();
    if (result != 0) {
        std::cerr << "create createTable ";
        return 0;
    }

    std::cout << "Server is listening on port " << PORT << "\n";

    while (true) {
        SOCKET clientSocket = accept(serverSocket, nullptr, nullptr);
        if (clientSocket == INVALID_SOCKET) {
            std::cerr << "Accept failed\n";
            continue;
        }

        std::thread clientThread(HandleThread, clientSocket);
        clientThread.detach();
    }

    WSACleanup();

    std::cout << "Server closed\n";
    return 0;
}
