#include "../include/db.h"
#include "../include/sqlite3.h"

#include <windows.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <iomanip>
#include <sstream>

namespace fs = std::filesystem;

namespace {

std::string colText(sqlite3_stmt* stmt, int col) {
    const unsigned char* txt = sqlite3_column_text(stmt, col);
    return txt ? reinterpret_cast<const char*>(txt) : "";
}

bool isAllDigits(const std::string& s) {
    if (s.empty()) return false;
    return std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isdigit(c) != 0; });
}

// Compact pure-C++ SHA-256 implementation for password hashing
std::string sha256Hex(const std::string& input) {
    static constexpr std::array<uint32_t, 64> K = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
    };

    auto rotr = [](uint32_t x, uint32_t n) -> uint32_t {
        return (x >> n) | (x << (32 - n));
    };

    std::vector<uint8_t> msg(input.begin(), input.end());
    uint64_t bitLen = static_cast<uint64_t>(msg.size()) * 8;
    msg.push_back(0x80);
    while ((msg.size() % 64) != 56) {
        msg.push_back(0x00);
    }
    for (int i = 7; i >= 0; --i) {
        msg.push_back(static_cast<uint8_t>((bitLen >> (i * 8)) & 0xFF));
    }

    std::array<uint32_t, 8> H = {
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
        0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19
    };

    for (size_t offset = 0; offset < msg.size(); offset += 64) {
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            w[i] = (static_cast<uint32_t>(msg[offset + i * 4]) << 24) |
                   (static_cast<uint32_t>(msg[offset + i * 4 + 1]) << 16) |
                   (static_cast<uint32_t>(msg[offset + i * 4 + 2]) << 8) |
                   (static_cast<uint32_t>(msg[offset + i * 4 + 3]));
        }
        for (int i = 16; i < 64; ++i) {
            uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }

        uint32_t a = H[0], b = H[1], c = H[2], d = H[3];
        uint32_t e = H[4], f = H[5], g = H[6], h = H[7];

        for (int i = 0; i < 64; ++i) {
            uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            uint32_t ch = (e & f) ^ ((~e) & g);
            uint32_t temp1 = h + S1 + ch + K[i] + w[i];
            uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            uint32_t temp2 = S0 + maj;

            h = g; g = f; f = e; e = d + temp1;
            d = c; c = b; b = a; a = temp1 + temp2;
        }

        H[0] += a; H[1] += b; H[2] += c; H[3] += d;
        H[4] += e; H[5] += f; H[6] += g; H[7] += h;
    }

    std::ostringstream oss;
    oss << std::hex << std::setfill('0');
    for (uint32_t v : H) {
        oss << std::setw(8) << v;
    }
    return oss.str();
}

bool tableHasColumn(sqlite3* db, const std::string& table, const std::string& column) {
    std::string sql = "PRAGMA table_info(" + table + ");";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    bool found = false;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        if (colText(stmt, 1) == column) {
            found = true;
            break;
        }
    }
    sqlite3_finalize(stmt);
    return found;
}

} // namespace

Database::Database() = default;

Database::~Database() {
    close();
}

std::string Database::resolveDefaultDbPath() {
    // 1. Check relative to executable: <exeDir>/../db/company.sqlite3
    char exePath[MAX_PATH] = {0};
    DWORD len = GetModuleFileNameA(nullptr, exePath, MAX_PATH);
    if (len > 0 && len < MAX_PATH) {
        fs::path exeDir = fs::path(exePath).parent_path();
        fs::path candidate = exeDir.parent_path() / "db" / "company.sqlite3";
        if (fs::exists(candidate) || fs::exists(candidate.parent_path())) {
            return candidate.lexically_normal().string();
        }
    }
    // 2. Check current working directory: ./db/company.sqlite3
    fs::path cwdCandidate = fs::current_path() / "db" / "company.sqlite3";
    if (fs::exists(cwdCandidate) || fs::exists(cwdCandidate.parent_path())) {
        return cwdCandidate.lexically_normal().string();
    }
    // 3. Fallback: create ./db/company.sqlite3
    std::error_code ec;
    fs::create_directories(cwdCandidate.parent_path(), ec);
    return cwdCandidate.lexically_normal().string();
}

DbResult Database::open(const std::string& customPath) {
    close();
    dbPath_ = customPath.empty() ? resolveDefaultDbPath() : customPath;

    std::error_code ec;
    fs::path parent = fs::path(dbPath_).parent_path();
    if (!parent.empty()) {
        fs::create_directories(parent, ec);
    }

    int rc = sqlite3_open(dbPath_.c_str(), &db_);
    if (rc != SQLITE_OK) {
        std::string err = db_ ? sqlite3_errmsg(db_) : "Error desconocido";
        close();
        return {false, "Error al abrir la base de datos: " + err, 0};
    }

    sqlite3_exec(db_, "PRAGMA foreign_keys = ON;", nullptr, nullptr, nullptr);

    DbResult schemaRes = initSchema();
    if (!schemaRes.ok) {
        close();
        return schemaRes;
    }

    return {true, "Base de datos conectada: " + dbPath_, 0};
}

void Database::close() {
    if (db_) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
}

bool Database::isOpen() const {
    return db_ != nullptr;
}

std::string Database::getPath() const {
    return dbPath_;
}

DbResult Database::initSchema() {
    const char* createSql = R"SQL(
        CREATE TABLE IF NOT EXISTS department (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            departmentName TEXT NOT NULL UNIQUE
        );

        CREATE TABLE IF NOT EXISTS users (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            name TEXT NOT NULL,
            mail TEXT NOT NULL,
            msteams TEXT NOT NULL,
            idDep INTEGER NOT NULL,
            adUser TEXT NOT NULL UNIQUE,
            password TEXT NOT NULL DEFAULT '',
            FOREIGN KEY (idDep) REFERENCES department(id) ON DELETE RESTRICT
        );

        CREATE TABLE IF NOT EXISTS devices (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            status INTEGER NOT NULL DEFAULT 2 CHECK (status IN (0, 1, 2, 3)),
            brand TEXT NOT NULL,
            model TEXT NOT NULL,
            serial TEXT NOT NULL UNIQUE,
            cpu TEXT NOT NULL,
            rammem INTEGER NOT NULL,
            stomem INTEGER NOT NULL,
            so TEXT NOT NULL,
            idUser INTEGER,
            FOREIGN KEY (idUser) REFERENCES users(id) ON DELETE SET NULL
        );
    )SQL";

    char* errMsg = nullptr;
    int rc = sqlite3_exec(db_, createSql, nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        std::string err = errMsg ? errMsg : "Error creando esquema";
        sqlite3_free(errMsg);
        return {false, "Error inicializando esquema: " + err, 0};
    }

    // Migrate legacy `users` table if missing `password` column
    if (!tableHasColumn(db_, "users", "password")) {
        rc = sqlite3_exec(db_, "ALTER TABLE users ADD COLUMN password TEXT NOT NULL DEFAULT '';", nullptr, nullptr, &errMsg);
        if (rc != SQLITE_OK) {
            std::string err = errMsg ? errMsg : "Error migrando tabla users";
            sqlite3_free(errMsg);
            return {false, err, 0};
        }
    }

    // Migrate legacy `devices` table if it still has deprecated `ext` column
    if (tableHasColumn(db_, "devices", "ext")) {
        const char* migrateDevicesSql = R"SQL(
            PRAGMA foreign_keys = OFF;
            BEGIN TRANSACTION;
            CREATE TABLE devices_new (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                status INTEGER NOT NULL DEFAULT 2 CHECK (status IN (0, 1, 2, 3)),
                brand TEXT NOT NULL,
                model TEXT NOT NULL,
                serial TEXT NOT NULL UNIQUE,
                cpu TEXT NOT NULL,
                rammem INTEGER NOT NULL,
                stomem INTEGER NOT NULL,
                so TEXT NOT NULL,
                idUser INTEGER,
                FOREIGN KEY (idUser) REFERENCES users(id) ON DELETE SET NULL
            );
            INSERT INTO devices_new (id, status, brand, model, serial, cpu, rammem, stomem, so, idUser)
            SELECT id,
                   CASE WHEN status IN (0, 1, 2, 3) THEN status ELSE 2 END,
                   brand, model, serial, cpu, rammem, stomem, so,
                   CASE WHEN idUser <= 0 THEN NULL ELSE idUser END
            FROM devices;
            DROP TABLE devices;
            ALTER TABLE devices_new RENAME TO devices;
            COMMIT;
            PRAGMA foreign_keys = ON;
        )SQL";
        rc = sqlite3_exec(db_, migrateDevicesSql, nullptr, nullptr, &errMsg);
        if (rc != SQLITE_OK) {
            std::string err = errMsg ? errMsg : "Error migrando tabla devices";
            sqlite3_free(errMsg);
            sqlite3_exec(db_, "ROLLBACK; PRAGMA foreign_keys = ON;", nullptr, nullptr, nullptr);
            return {false, err, 0};
        }
    }

    return {true, "Esquema listo", 0};
}

std::string Database::hashPassword(const std::string& plain) {
    if (plain.empty()) return "";
    return sha256Hex("inv_cli_v1:" + plain);
}

// ==================== DEPARTMENTS ====================

DbResult Database::addDepartment(const std::string& name) {
    if (!db_) return {false, "Base de datos no conectada", 0};
    if (name.empty()) return {false, "El nombre del departamento no puede estar vacio", 0};

    const char* sql = "INSERT INTO department (departmentName) VALUES (?);";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db_), 0};
    }
    sqlite3_bind_text(stmt, 1, name.c_str(), -1, SQLITE_TRANSIENT);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (rc != SQLITE_DONE) {
        return {false, std::string("No se pudo registrar departamento: ") + sqlite3_errmsg(db_), 0};
    }
    int id = static_cast<int>(sqlite3_last_insert_rowid(db_));
    return {true, "Departamento registrado con ID " + std::to_string(id), id};
}

std::vector<Department> Database::listDepartments() const {
    std::vector<Department> out;
    if (!db_) return out;

    const char* sql = "SELECT id, departmentName FROM department ORDER BY id ASC;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return out;

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        Department d;
        d.id = sqlite3_column_int(stmt, 0);
        d.departmentName = colText(stmt, 1);
        out.push_back(std::move(d));
    }
    sqlite3_finalize(stmt);
    return out;
}

std::vector<Department> Database::searchDepartments(const std::string& query) const {
    std::vector<Department> out;
    if (!db_) return out;

    const char* sql = "SELECT id, departmentName FROM department "
                      "WHERE departmentName LIKE ? OR CAST(id AS TEXT) = ? ORDER BY id ASC;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return out;

    std::string pattern = "%" + query + "%";
    sqlite3_bind_text(stmt, 1, pattern.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, query.c_str(), -1, SQLITE_TRANSIENT);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        Department d;
        d.id = sqlite3_column_int(stmt, 0);
        d.departmentName = colText(stmt, 1);
        out.push_back(std::move(d));
    }
    sqlite3_finalize(stmt);
    return out;
}

std::optional<Department> Database::getDepartmentById(int id) const {
    if (!db_) return std::nullopt;
    const char* sql = "SELECT id, departmentName FROM department WHERE id = ?;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return std::nullopt;

    sqlite3_bind_int(stmt, 1, id);
    std::optional<Department> res;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        Department d;
        d.id = sqlite3_column_int(stmt, 0);
        d.departmentName = colText(stmt, 1);
        res = std::move(d);
    }
    sqlite3_finalize(stmt);
    return res;
}

DbResult Database::updateDepartment(int id, const std::string& newName) {
    if (!db_) return {false, "Base de datos no conectada", 0};
    if (newName.empty()) return {false, "El nombre no puede estar vacio", 0};

    const char* sql = "UPDATE department SET departmentName = ? WHERE id = ?;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db_), 0};
    }
    sqlite3_bind_text(stmt, 1, newName.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 2, id);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (rc != SQLITE_DONE) {
        return {false, std::string("Error actualizando departamento: ") + sqlite3_errmsg(db_), 0};
    }
    if (sqlite3_changes(db_) == 0) {
        return {false, "No se encontro departamento con ID " + std::to_string(id), 0};
    }
    return {true, "Departamento actualizado correctamente", id};
}

DbResult Database::removeDepartment(int id) {
    if (!db_) return {false, "Base de datos no conectada", 0};

    const char* sql = "DELETE FROM department WHERE id = ?;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db_), 0};
    }
    sqlite3_bind_int(stmt, 1, id);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (rc != SQLITE_DONE) {
        return {false, "No se puede eliminar: verifica que no tenga usuarios asignados (" + std::string(sqlite3_errmsg(db_)) + ")", 0};
    }
    if (sqlite3_changes(db_) == 0) {
        return {false, "No se encontro departamento con ID " + std::to_string(id), 0};
    }
    return {true, "Departamento eliminado correctamente", id};
}

// ==================== USERS ====================

DbResult Database::addUser(const User& user) {
    if (!db_) return {false, "Base de datos no conectada", 0};
    if (user.name.empty() || user.adUser.empty()) {
        return {false, "Nombre y usuario AD son obligatorios", 0};
    }

    const char* sql = "INSERT INTO users (name, mail, msteams, idDep, adUser, password) "
                      "VALUES (?, ?, ?, ?, ?, ?);";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db_), 0};
    }
    sqlite3_bind_text(stmt, 1, user.name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, user.mail.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, user.msteams.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 4, user.idDep);
    sqlite3_bind_text(stmt, 5, user.adUser.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 6, user.password.c_str(), -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (rc != SQLITE_DONE) {
        return {false, std::string("Error registrando usuario: ") + sqlite3_errmsg(db_), 0};
    }
    int id = static_cast<int>(sqlite3_last_insert_rowid(db_));
    return {true, "Usuario registrado con ID " + std::to_string(id), id};
}

std::vector<User> Database::listUsers() const {
    std::vector<User> out;
    if (!db_) return out;

    const char* sql =
        "SELECT u.id, u.name, u.mail, u.msteams, u.idDep, COALESCE(d.departmentName, 'N/A'), u.adUser, u.password "
        "FROM users u LEFT JOIN department d ON u.idDep = d.id ORDER BY u.id ASC;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return out;

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        User u;
        u.id = sqlite3_column_int(stmt, 0);
        u.name = colText(stmt, 1);
        u.mail = colText(stmt, 2);
        u.msteams = colText(stmt, 3);
        u.idDep = sqlite3_column_int(stmt, 4);
        u.departmentName = colText(stmt, 5);
        u.adUser = colText(stmt, 6);
        u.password = colText(stmt, 7);
        out.push_back(std::move(u));
    }
    sqlite3_finalize(stmt);
    return out;
}

std::vector<User> Database::searchUsers(const std::string& query) const {
    std::vector<User> out;
    if (!db_) return out;

    const char* sql =
        "SELECT u.id, u.name, u.mail, u.msteams, u.idDep, COALESCE(d.departmentName, 'N/A'), u.adUser, u.password "
        "FROM users u LEFT JOIN department d ON u.idDep = d.id "
        "WHERE u.name LIKE ? OR u.adUser LIKE ? OR u.mail LIKE ? OR d.departmentName LIKE ? OR CAST(u.id AS TEXT) = ? "
        "ORDER BY u.id ASC;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return out;

    std::string pattern = "%" + query + "%";
    sqlite3_bind_text(stmt, 1, pattern.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, pattern.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, pattern.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, pattern.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, query.c_str(), -1, SQLITE_TRANSIENT);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        User u;
        u.id = sqlite3_column_int(stmt, 0);
        u.name = colText(stmt, 1);
        u.mail = colText(stmt, 2);
        u.msteams = colText(stmt, 3);
        u.idDep = sqlite3_column_int(stmt, 4);
        u.departmentName = colText(stmt, 5);
        u.adUser = colText(stmt, 6);
        u.password = colText(stmt, 7);
        out.push_back(std::move(u));
    }
    sqlite3_finalize(stmt);
    return out;
}

std::optional<User> Database::getUserByIdOrAd(const std::string& identifier) const {
    if (!db_ || identifier.empty()) return std::nullopt;

    const char* sql = isAllDigits(identifier)
        ? "SELECT u.id, u.name, u.mail, u.msteams, u.idDep, COALESCE(d.departmentName, 'N/A'), u.adUser, u.password "
          "FROM users u LEFT JOIN department d ON u.idDep = d.id WHERE u.id = ? OR LOWER(u.adUser) = LOWER(?);"
        : "SELECT u.id, u.name, u.mail, u.msteams, u.idDep, COALESCE(d.departmentName, 'N/A'), u.adUser, u.password "
          "FROM users u LEFT JOIN department d ON u.idDep = d.id WHERE LOWER(u.adUser) = LOWER(?);";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return std::nullopt;

    if (isAllDigits(identifier)) {
        sqlite3_bind_int(stmt, 1, std::stoi(identifier));
        sqlite3_bind_text(stmt, 2, identifier.c_str(), -1, SQLITE_TRANSIENT);
    } else {
        sqlite3_bind_text(stmt, 1, identifier.c_str(), -1, SQLITE_TRANSIENT);
    }

    std::optional<User> res;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        User u;
        u.id = sqlite3_column_int(stmt, 0);
        u.name = colText(stmt, 1);
        u.mail = colText(stmt, 2);
        u.msteams = colText(stmt, 3);
        u.idDep = sqlite3_column_int(stmt, 4);
        u.departmentName = colText(stmt, 5);
        u.adUser = colText(stmt, 6);
        u.password = colText(stmt, 7);
        res = std::move(u);
    }
    sqlite3_finalize(stmt);
    return res;
}

DbResult Database::updateUser(const User& user, bool updatePassword) {
    if (!db_) return {false, "Base de datos no conectada", 0};

    const char* sql = updatePassword
        ? "UPDATE users SET name = ?, mail = ?, msteams = ?, idDep = ?, adUser = ?, password = ? WHERE id = ?;"
        : "UPDATE users SET name = ?, mail = ?, msteams = ?, idDep = ?, adUser = ? WHERE id = ?;";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db_), 0};
    }

    sqlite3_bind_text(stmt, 1, user.name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, user.mail.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, user.msteams.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 4, user.idDep);
    sqlite3_bind_text(stmt, 5, user.adUser.c_str(), -1, SQLITE_TRANSIENT);
    if (updatePassword) {
        sqlite3_bind_text(stmt, 6, user.password.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 7, user.id);
    } else {
        sqlite3_bind_int(stmt, 6, user.id);
    }

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (rc != SQLITE_DONE) {
        return {false, std::string("Error actualizando usuario: ") + sqlite3_errmsg(db_), 0};
    }
    if (sqlite3_changes(db_) == 0) {
        return {false, "No se encontro el usuario especificado", 0};
    }
    return {true, "Usuario actualizado correctamente", user.id};
}

DbResult Database::removeUser(int id) {
    if (!db_) return {false, "Base de datos no conectada", 0};

    // Unassign devices owned by this user and mark them Disponible if they were Activo
    {
        const char* unassignSql = "UPDATE devices SET idUser = NULL, status = CASE WHEN status = 1 THEN 2 ELSE status END WHERE idUser = ?;";
        sqlite3_stmt* ustmt = nullptr;
        if (sqlite3_prepare_v2(db_, unassignSql, -1, &ustmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_int(ustmt, 1, id);
            sqlite3_step(ustmt);
            sqlite3_finalize(ustmt);
        }
    }

    const char* sql = "DELETE FROM users WHERE id = ?;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db_), 0};
    }
    sqlite3_bind_int(stmt, 1, id);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (rc != SQLITE_DONE) {
        return {false, std::string("Error eliminando usuario: ") + sqlite3_errmsg(db_), 0};
    }
    if (sqlite3_changes(db_) == 0) {
        return {false, "No se encontro usuario con ID " + std::to_string(id), 0};
    }
    return {true, "Usuario eliminado correctamente (equipos asignados liberados)", id};
}

// ==================== DEVICES ====================

DbResult Database::addDevice(const Device& device) {
    if (!db_) return {false, "Base de datos no conectada", 0};
    if (device.brand.empty() || device.model.empty() || device.serial.empty()) {
        return {false, "Marca, modelo y numero de serie son obligatorios", 0};
    }

    const char* sql =
        "INSERT INTO devices (status, brand, model, serial, cpu, rammem, stomem, so, idUser) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?);";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db_), 0};
    }

    sqlite3_bind_int(stmt, 1, device.status);
    sqlite3_bind_text(stmt, 2, device.brand.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, device.model.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, device.serial.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, device.cpu.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 6, device.rammem);
    sqlite3_bind_int(stmt, 7, device.stomem);
    sqlite3_bind_text(stmt, 8, device.so.c_str(), -1, SQLITE_TRANSIENT);
    if (device.idUser > 0) {
        sqlite3_bind_int(stmt, 9, device.idUser);
    } else {
        sqlite3_bind_null(stmt, 9);
    }

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (rc != SQLITE_DONE) {
        return {false, std::string("Error registrando equipo: ") + sqlite3_errmsg(db_), 0};
    }
    int id = static_cast<int>(sqlite3_last_insert_rowid(db_));
    return {true, "Equipo registrado con ID " + std::to_string(id), id};
}

std::vector<Device> Database::listDevices(int statusFilter) const {
    std::vector<Device> out;
    if (!db_) return out;

    const char* sql = (statusFilter >= 0 && statusFilter <= 3)
        ? "SELECT d.id, d.status, d.brand, d.model, d.serial, d.cpu, d.rammem, d.stomem, d.so, "
          "COALESCE(d.idUser, 0), COALESCE(u.name, 'Sin asignar'), COALESCE(u.adUser, '-') "
          "FROM devices d LEFT JOIN users u ON d.idUser = u.id WHERE d.status = ? ORDER BY d.id ASC;"
        : "SELECT d.id, d.status, d.brand, d.model, d.serial, d.cpu, d.rammem, d.stomem, d.so, "
          "COALESCE(d.idUser, 0), COALESCE(u.name, 'Sin asignar'), COALESCE(u.adUser, '-') "
          "FROM devices d LEFT JOIN users u ON d.idUser = u.id ORDER BY d.id ASC;";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return out;

    if (statusFilter >= 0 && statusFilter <= 3) {
        sqlite3_bind_int(stmt, 1, statusFilter);
    }

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        Device dev;
        dev.id = sqlite3_column_int(stmt, 0);
        dev.status = sqlite3_column_int(stmt, 1);
        dev.brand = colText(stmt, 2);
        dev.model = colText(stmt, 3);
        dev.serial = colText(stmt, 4);
        dev.cpu = colText(stmt, 5);
        dev.rammem = sqlite3_column_int(stmt, 6);
        dev.stomem = sqlite3_column_int(stmt, 7);
        dev.so = colText(stmt, 8);
        dev.idUser = sqlite3_column_int(stmt, 9);
        dev.userName = colText(stmt, 10);
        dev.userAd = colText(stmt, 11);
        out.push_back(std::move(dev));
    }
    sqlite3_finalize(stmt);
    return out;
}

std::vector<Device> Database::searchDevices(const std::string& query) const {
    std::vector<Device> out;
    if (!db_) return out;

    int parsedStatus = parseDeviceStatus(query);
    if (parsedStatus >= 0 && !isAllDigits(query)) {
        return listDevices(parsedStatus);
    }

    const char* sql =
        "SELECT d.id, d.status, d.brand, d.model, d.serial, d.cpu, d.rammem, d.stomem, d.so, "
        "COALESCE(d.idUser, 0), COALESCE(u.name, 'Sin asignar'), COALESCE(u.adUser, '-') "
        "FROM devices d LEFT JOIN users u ON d.idUser = u.id "
        "WHERE d.serial LIKE ? OR d.brand LIKE ? OR d.model LIKE ? OR d.cpu LIKE ? "
        "OR d.so LIKE ? OR u.name LIKE ? OR u.adUser LIKE ? OR CAST(d.id AS TEXT) = ? "
        "ORDER BY d.id ASC;";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return out;

    std::string pattern = "%" + query + "%";
    for (int i = 1; i <= 7; ++i) {
        sqlite3_bind_text(stmt, i, pattern.c_str(), -1, SQLITE_TRANSIENT);
    }
    sqlite3_bind_text(stmt, 8, query.c_str(), -1, SQLITE_TRANSIENT);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        Device dev;
        dev.id = sqlite3_column_int(stmt, 0);
        dev.status = sqlite3_column_int(stmt, 1);
        dev.brand = colText(stmt, 2);
        dev.model = colText(stmt, 3);
        dev.serial = colText(stmt, 4);
        dev.cpu = colText(stmt, 5);
        dev.rammem = sqlite3_column_int(stmt, 6);
        dev.stomem = sqlite3_column_int(stmt, 7);
        dev.so = colText(stmt, 8);
        dev.idUser = sqlite3_column_int(stmt, 9);
        dev.userName = colText(stmt, 10);
        dev.userAd = colText(stmt, 11);
        out.push_back(std::move(dev));
    }
    sqlite3_finalize(stmt);
    return out;
}

std::optional<Device> Database::getDeviceByIdOrSerial(const std::string& identifier) const {
    if (!db_ || identifier.empty()) return std::nullopt;

    const char* sql = isAllDigits(identifier)
        ? "SELECT d.id, d.status, d.brand, d.model, d.serial, d.cpu, d.rammem, d.stomem, d.so, "
          "COALESCE(d.idUser, 0), COALESCE(u.name, 'Sin asignar'), COALESCE(u.adUser, '-') "
          "FROM devices d LEFT JOIN users u ON d.idUser = u.id WHERE d.id = ? OR LOWER(d.serial) = LOWER(?);"
        : "SELECT d.id, d.status, d.brand, d.model, d.serial, d.cpu, d.rammem, d.stomem, d.so, "
          "COALESCE(d.idUser, 0), COALESCE(u.name, 'Sin asignar'), COALESCE(u.adUser, '-') "
          "FROM devices d LEFT JOIN users u ON d.idUser = u.id WHERE LOWER(d.serial) = LOWER(?);";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return std::nullopt;

    if (isAllDigits(identifier)) {
        sqlite3_bind_int(stmt, 1, std::stoi(identifier));
        sqlite3_bind_text(stmt, 2, identifier.c_str(), -1, SQLITE_TRANSIENT);
    } else {
        sqlite3_bind_text(stmt, 1, identifier.c_str(), -1, SQLITE_TRANSIENT);
    }

    std::optional<Device> res;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        Device dev;
        dev.id = sqlite3_column_int(stmt, 0);
        dev.status = sqlite3_column_int(stmt, 1);
        dev.brand = colText(stmt, 2);
        dev.model = colText(stmt, 3);
        dev.serial = colText(stmt, 4);
        dev.cpu = colText(stmt, 5);
        dev.rammem = sqlite3_column_int(stmt, 6);
        dev.stomem = sqlite3_column_int(stmt, 7);
        dev.so = colText(stmt, 8);
        dev.idUser = sqlite3_column_int(stmt, 9);
        dev.userName = colText(stmt, 10);
        dev.userAd = colText(stmt, 11);
        res = std::move(dev);
    }
    sqlite3_finalize(stmt);
    return res;
}

DbResult Database::updateDevice(const Device& device) {
    if (!db_) return {false, "Base de datos no conectada", 0};

    const char* sql =
        "UPDATE devices SET status = ?, brand = ?, model = ?, serial = ?, cpu = ?, "
        "rammem = ?, stomem = ?, so = ?, idUser = ? WHERE id = ?;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db_), 0};
    }

    sqlite3_bind_int(stmt, 1, device.status);
    sqlite3_bind_text(stmt, 2, device.brand.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, device.model.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, device.serial.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, device.cpu.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 6, device.rammem);
    sqlite3_bind_int(stmt, 7, device.stomem);
    sqlite3_bind_text(stmt, 8, device.so.c_str(), -1, SQLITE_TRANSIENT);
    if (device.idUser > 0) {
        sqlite3_bind_int(stmt, 9, device.idUser);
    } else {
        sqlite3_bind_null(stmt, 9);
    }
    sqlite3_bind_int(stmt, 10, device.id);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (rc != SQLITE_DONE) {
        return {false, std::string("Error actualizando equipo: ") + sqlite3_errmsg(db_), 0};
    }
    if (sqlite3_changes(db_) == 0) {
        return {false, "No se encontro equipo con ID " + std::to_string(device.id), 0};
    }
    return {true, "Equipo actualizado correctamente", device.id};
}

DbResult Database::removeDevice(int id) {
    if (!db_) return {false, "Base de datos no conectada", 0};

    const char* sql = "DELETE FROM devices WHERE id = ?;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db_), 0};
    }
    sqlite3_bind_int(stmt, 1, id);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (rc != SQLITE_DONE) {
        return {false, std::string("Error eliminando equipo: ") + sqlite3_errmsg(db_), 0};
    }
    if (sqlite3_changes(db_) == 0) {
        return {false, "No se encontro equipo con ID " + std::to_string(id), 0};
    }
    return {true, "Equipo eliminado correctamente", id};
}

// ==================== STATS ====================

InventoryStats Database::getStats() const {
    InventoryStats stats;
    if (!db_) return stats;

    auto queryCount = [this](const char* sql) -> int {
        sqlite3_stmt* stmt = nullptr;
        int val = 0;
        if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            if (sqlite3_step(stmt) == SQLITE_ROW) {
                val = sqlite3_column_int(stmt, 0);
            }
            sqlite3_finalize(stmt);
        }
        return val;
    };

    stats.totalDevices = queryCount("SELECT COUNT(*) FROM devices;");
    stats.devicesBaja = queryCount("SELECT COUNT(*) FROM devices WHERE status = 0;");
    stats.devicesActivo = queryCount("SELECT COUNT(*) FROM devices WHERE status = 1;");
    stats.devicesDisponible = queryCount("SELECT COUNT(*) FROM devices WHERE status = 2;");
    stats.devicesReparacion = queryCount("SELECT COUNT(*) FROM devices WHERE status = 3;");
    stats.totalUsers = queryCount("SELECT COUNT(*) FROM users;");
    stats.totalDepartments = queryCount("SELECT COUNT(*) FROM department;");
    return stats;
}
