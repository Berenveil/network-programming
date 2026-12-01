#include "DataBase.h"
#include "SQLite/sqlite3.h"
#include <windows.h>
#include <bcrypt.h>
#include <cstring>

#pragma comment(lib, "bcrypt.lib")

static sqlite3* db = nullptr;
using Salt = unsigned char[16];
using Hash = unsigned char[32];

int openDB() {
    // В старом файле db таблица USERS содержала столбец PASSWORD.
    return sqlite3_open("users.db", &db);
}

int createTable() {
    const char* sql =
        "CREATE TABLE IF NOT EXISTS USERS ("
        "ID INTEGER PRIMARY KEY AUTOINCREMENT, "
        "LOGIN TEXT NOT NULL UNIQUE, "
        "SALT BLOB NOT NULL UNIQUE, "
        "HASH BLOB NOT NULL)";
    return sqlite3_exec(db, sql, nullptr, nullptr, nullptr);
}

static bool hashPassword(std::string password, Salt& salt, Hash& hash) {
    return BCryptDeriveKeyPBKDF2(
        BCRYPT_HMAC_SHA256_ALG_HANDLE,
        reinterpret_cast<unsigned char*>(&password[0]), static_cast<ULONG>(password.size()),
        salt, sizeof(salt), 600000, hash, sizeof(hash), 0
    ) == 0;
}

int registerUser(const std::string& username, const std::string& password, std::string& response) {
    Salt salt{};
    Hash hash{};
    if (BCryptGenRandom(nullptr, salt, sizeof(salt), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0 ||
        !hashPassword(password, salt, hash)) {
        response = "Не удалось создать хэш пароля.";
        return SQLITE_ERROR;
    }

    const char* sql = "INSERT INTO USERS (LOGIN, SALT, HASH) VALUES (?, ?, ?)";
    sqlite3_stmt* stmt = nullptr;
    int result = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (result == SQLITE_OK) {
        result = sqlite3_bind_text(stmt, 1, username.c_str(), -1, SQLITE_TRANSIENT);
    }
    if (result == SQLITE_OK) {
        result = sqlite3_bind_blob(stmt, 2, salt, sizeof(salt), SQLITE_TRANSIENT);
    }
    if (result == SQLITE_OK) {
        result = sqlite3_bind_blob(stmt, 3, hash, sizeof(hash), SQLITE_TRANSIENT);
    }
    if (result == SQLITE_OK) {
        result = sqlite3_step(stmt);
    }
    sqlite3_finalize(stmt);

    if (result != SQLITE_DONE) {
        response = "Не удалось зарегистрироваться.";
        return result;
    }
    response = "Вы зарегистрировались!";
    return SQLITE_OK;
}

int checkAuth(const std::string& username, const std::string& password, std::string& response) {
    const char* sql = "SELECT SALT, HASH FROM USERS WHERE LOGIN = ?";
    sqlite3_stmt* stmt = nullptr;
    int result = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (result == SQLITE_OK) {
        result = sqlite3_bind_text(stmt, 1, username.c_str(), -1, SQLITE_TRANSIENT);
    }
    if (result == SQLITE_OK) {
        result = sqlite3_step(stmt);
    }

    if (result != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        if (result == SQLITE_DONE) {
            response = "Пользователь не найден";
            return SQLITE_NOTFOUND;
        }
        response = "Не удалось найти пользователя в базе.";
        return result;
    }

    // Логин уже есть. Для проверки берём ту же соль, что и при регистрации.
    Salt salt{};
    Hash storedHash{};
    const void* saltBlob = sqlite3_column_blob(stmt, 0);
    const void* hashBlob = sqlite3_column_blob(stmt, 1);
    if (!saltBlob || !hashBlob || sqlite3_column_bytes(stmt, 0) != sizeof(salt) ||
        sqlite3_column_bytes(stmt, 1) != sizeof(storedHash)) {
        sqlite3_finalize(stmt);
        response = "Не удалось прочитать соль и хэш пользователя.";
        return SQLITE_ERROR;
    }
    std::memcpy(salt, saltBlob, sizeof(salt));
    std::memcpy(storedHash, hashBlob, sizeof(storedHash));
    sqlite3_finalize(stmt);

    Hash enteredHash{};
    if (!hashPassword(password, salt, enteredHash)) {
        response = "Не удалось проверить пароль.";
        return SQLITE_ERROR;
    }
    if (std::memcmp(enteredHash, storedHash, sizeof(storedHash)) != 0) {
        response = "Неверный пароль!";
        return SQLITE_AUTH;
    }
    response = "Вы вошли в аккаунт!";
    return SQLITE_OK;
}
