#ifndef DB_H
#define DB_H

#include "models.h"
#include <optional>
#include <string>
#include <vector>

struct DbResult {
    bool ok = false;
    std::string message;
    int affectedId = 0;
};

class Database {
public:
    Database();
    ~Database();

    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    DbResult open(const std::string& customPath = "");
    void close();
    bool isOpen() const;
    std::string getPath() const;

    // Department CRUD
    DbResult addDepartment(const std::string& name);
    std::vector<Department> listDepartments() const;
    std::vector<Department> searchDepartments(const std::string& query) const;
    std::optional<Department> getDepartmentById(int id) const;
    DbResult updateDepartment(int id, const std::string& newName);
    DbResult removeDepartment(int id);

    // User CRUD
    DbResult addUser(const User& user);
    std::vector<User> listUsers() const;
    std::vector<User> searchUsers(const std::string& query) const;
    std::optional<User> getUserByIdOrAd(const std::string& identifier) const;
    DbResult updateUser(const User& user, bool updatePassword);
    DbResult removeUser(int id);

    // Device CRUD
    DbResult addDevice(const Device& device);
    std::vector<Device> listDevices(int statusFilter = -1) const;
    std::vector<Device> searchDevices(const std::string& query) const;
    std::optional<Device> getDeviceByIdOrSerial(const std::string& identifier) const;
    DbResult updateDevice(const Device& device);
    DbResult removeDevice(int id);

    // Stats
    InventoryStats getStats() const;

    // Password hashing utility (SHA-256 hex)
    static std::string hashPassword(const std::string& plain);

private:
    struct sqlite3* db_ = nullptr;
    std::string dbPath_;

    DbResult initSchema();
    static std::string resolveDefaultDbPath();
};

#endif
