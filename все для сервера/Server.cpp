#include <winsock2.h>
#include <ws2tcpip.h>
#define FMT_HEADER_ONLY
#include "fmt/format.h"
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

void HandleThread(SOCKET clientSocket) {
    std::string username;
    std::string password;
    std::string userInfo;
    char buffer[4096];
    int bytesReceived = 0;

    bytesReceived = recv(clientSocket, buffer, sizeof(buffer), 0);
    buffer[bytesReceived] = '\0';
    userInfo = buffer;
    int pos = userInfo.find(":");
    username = userInfo.substr(0, pos);
    password = userInfo.substr(pos + 1);

    std::string response;
    int result = checkAuth(username, password, response);
    if (result != 0) {
        std::cerr << "Не удалось зарегестировать пользователя: " << username << std::endl;
    }

    result = send(clientSocket, response.c_str(), response.size(), 0);
    if (result != SOCKET_ERROR) {
        std::cerr << "failed send response" << std::endl;
    }

    if (bytesReceived > 0) {
        std::lock_guard<std::mutex> lock(outputMutex);
        fmt::print("Клиент: {} подключился\n", username);
        std::fflush(stdout);
    }

    do {
        bytesReceived = recv(clientSocket, buffer, sizeof(buffer), 0);
        if (bytesReceived > 0) {
            buffer[bytesReceived] = '\0';
            std::lock_guard<std::mutex> lock(outputMutex);
            fmt::print("[{}]: {}\n", username, buffer);
            std::fflush(stdout);
            // Отправка ответа
            std::string response = "Получен ответ от сервера: ";
            response +="["+ username+"]"+ buffer;
            for (auto client : clients) {
                if (client == clientSocket) {
                    continue;
                }
                int sendResult = send(client, buffer, response.size(), 0);
                if (sendResult == SOCKET_ERROR) {
                    fmt::print("Send failed {}\n", WSAGetLastError());
                    std::fflush(stdout);
                }
            }
        }
        else if (bytesReceived == 0) {
            std::lock_guard<std::mutex> lock(outputMutex);
            fmt::print("Клиент отключился\n");
            clients.remove(clientSocket);
            closesocket(clientSocket);
        }
        else {
            std::lock_guard<std::mutex> lock(outputMutex);
            fmt::print("Клиент отключился\n");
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

    fmt::print("Server is listening on port {}\n", PORT);

    while (true) {
        SOCKET clientSocket = accept(serverSocket, nullptr, nullptr);
        if (clientSocket == INVALID_SOCKET) {
            std::cerr << "Accept failed\n";
            continue;
        }

        clients.push_back(clientSocket);

        std::thread clientThread(HandleThread, clientSocket);
        clientThread.detach();
    }

    WSACleanup();

    fmt::print("Server closed\n");
    return 0;
}