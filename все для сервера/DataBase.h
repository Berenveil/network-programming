#pragma once
#include <string>

int openDB();
int createTable();
int registerUser(const std::string& username, const std::string& password, std::string& response);
int checkAuth(const std::string& username, const std::string& password, std::string& response);
