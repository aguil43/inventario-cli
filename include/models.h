#ifndef MODELS_H
#define MODELS_H

#include <string>

enum class DeviceStatus : int {
    Baja = 0,
    Activo = 1,
    Disponible = 2,
    Reparacion = 3
};

inline std::string deviceStatusToString(int status) {
    switch (status) {
        case 0: return "Baja";
        case 1: return "Activo";
        case 2: return "Disponible";
        case 3: return "En reparacion";
        default: return "Desconocido";
    }
}

inline int parseDeviceStatus(const std::string& raw) {
    if (raw == "0" || raw == "baja" || raw == "BAJA" || raw == "Baja") return 0;
    if (raw == "1" || raw == "activo" || raw == "ACTIVO" || raw == "Activo") return 1;
    if (raw == "2" || raw == "disponible" || raw == "DISPONIBLE" || raw == "Disponible") return 2;
    if (raw == "3" || raw == "reparacion" || raw == "REPARACION" || raw == "Reparacion" || raw == "en reparacion") return 3;
    return -1;
}

struct Department {
    int id = 0;
    std::string departmentName;
};

struct User {
    int id = 0;
    std::string name;
    std::string mail;
    std::string msteams;
    int idDep = 0;
    std::string departmentName; // populated via JOIN
    std::string adUser;
    std::string password;       // stored as SHA-256 hex hash
};

struct Device {
    int id = 0;
    int status = static_cast<int>(DeviceStatus::Disponible);
    std::string brand;
    std::string model;
    std::string serial;
    std::string cpu;
    int rammem = 0;
    int stomem = 0;
    std::string so;
    int idUser = 0;             // 0 = unassigned (stored as NULL in DB)
    std::string userName;       // populated via JOIN
    std::string userAd;         // populated via JOIN
};

struct InventoryStats {
    int totalDevices = 0;
    int devicesBaja = 0;
    int devicesActivo = 0;
    int devicesDisponible = 0;
    int devicesReparacion = 0;
    int totalUsers = 0;
    int totalDepartments = 0;
};

#endif
