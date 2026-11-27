#include "../include/commands.h"

#include <algorithm>
#include <cctype>
#include <iostream>
#include <sstream>

using namespace std;

namespace {

string toLower(string s) {
    transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(tolower(c)); });
    return s;
}

bool parsePositiveInt(const string& s, int& out, bool allowZero = false) {
    if (s.empty()) return false;
    for (unsigned char c : s) {
        if (!isdigit(c)) return false;
    }
    try {
        int val = stoi(s);
        if (allowZero ? (val >= 0) : (val > 0)) {
            out = val;
            return true;
        }
    } catch (...) {
        return false;
    }
    return false;
}

} // namespace

CommandController::CommandController(Database& db, TerminalUI& ui)
    : db_(db), ui_(ui) {}

vector<string> CommandController::tokenize(const string& line) {
    vector<string> tokens;
    string current;
    bool inQuotes = false;
    char quoteChar = '\0';

    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (inQuotes) {
            if (c == quoteChar) {
                inQuotes = false;
            } else {
                current.push_back(c);
            }
        } else {
            if (c == '"' || c == '\'') {
                inQuotes = true;
                quoteChar = c;
            } else if (isspace(static_cast<unsigned char>(c))) {
                if (!current.empty()) {
                    tokens.push_back(current);
                    current.clear();
                }
            } else {
                current.push_back(c);
            }
        }
    }
    if (!current.empty()) {
        tokens.push_back(current);
    }
    return tokens;
}

bool CommandController::executeLine(const string& line) {
    vector<string> tokens = tokenize(line);
    if (tokens.empty()) return true;

    string cmd = toLower(tokens[0]);

    if (cmd == "exit" || cmd == "quit") {
        ui_.appendInfo("Saliendo del gestor de inventario...");
        return false;
    }
    if (cmd == "clear" || cmd == "cls") {
        ui_.clearLog();
        return true;
    }
    if (cmd == "help" || cmd == "?") {
        showGeneralHelp();
        return true;
    }
    if (cmd == "db" || cmd == "status" || cmd == "stats") {
        showStats();
        return true;
    }
    if (cmd == "dept" || cmd == "department" || cmd == "depto") {
        ui_.setEntity(ActiveEntity::Departments);
        handleDepartmentCommand(tokens);
        return true;
    }
    if (cmd == "users" || cmd == "user") {
        ui_.setEntity(ActiveEntity::Users);
        handleUsersCommand(tokens);
        return true;
    }
    if (cmd == "device" || cmd == "devices" || cmd == "equipos") {
        ui_.setEntity(ActiveEntity::Devices);
        handleDeviceCommand(tokens);
        return true;
    }

    ui_.appendError("Comando no reconocido: '" + tokens[0] + "'. Escribe 'help' para ver la ayuda.");
    return true;
}

void CommandController::showGeneralHelp() {
    ui_.appendLine("");
    ui_.appendLine("\033[1;36m=== AYUDA GENERAL - INVENTARIO CLI ===\033[0m");
    ui_.appendLine("  \033[1mComandos generales:\033[0m");
    ui_.appendLine("    help | ?                        Muestra esta ayuda");
    ui_.appendLine("    status | stats | db             Muestra estado de BD y resumen del inventario");
    ui_.appendLine("    clear | cls                     Limpia el historial en pantalla");
    ui_.appendLine("    exit | quit                     Cierra la aplicacion");
    ui_.appendLine("");
    ui_.appendLine("  \033[1mDepartamentos (dept):\033[0m");
    ui_.appendLine("    dept -add [nombre]              Registra un departamento");
    ui_.appendLine("    dept -list                      Lista todos los departamentos");
    ui_.appendLine("    dept -search [termino]          Busca departamentos por ID o nombre");
    ui_.appendLine("    dept -change [id]               Modifica un departamento");
    ui_.appendLine("    dept -remove [id]               Elimina un departamento");
    ui_.appendLine("    dept -?                         Ayuda del comando dept");
    ui_.appendLine("");
    ui_.appendLine("  \033[1mUsuarios (users):\033[0m");
    ui_.appendLine("    users -add [adUser]             Registra un usuario (con contrasena oculta)");
    ui_.appendLine("    users -list                     Lista todos los usuarios");
    ui_.appendLine("    users -search [termino]         Busca por nombre, adUser, correo o depto");
    ui_.appendLine("    users -change [adUser|id] [*|x] Modifica usuario (* cambiar clave, x conservar)");
    ui_.appendLine("    users -remove [adUser|id]       Elimina un usuario y libera sus equipos");
    ui_.appendLine("    users -?                        Ayuda del comando users");
    ui_.appendLine("");
    ui_.appendLine("  \033[1mEquipos (device):\033[0m");
    ui_.appendLine("    device -add [serial]            Registra un equipo");
    ui_.appendLine("    device -list [estado]           Lista equipos (filtro: baja|activo|disponible|reparacion)");
    ui_.appendLine("    device -search [termino]        Busca por serie, marca, modelo, CPU, SO o usuario");
    ui_.appendLine("    device -change [serial|id]      Modifica un equipo");
    ui_.appendLine("    device -remove [serial|id]      Elimina un equipo");
    ui_.appendLine("    device -?                       Ayuda del comando device");
    ui_.appendLine("");
    ui_.appendLine("  \033[1mAtajos de teclado:\033[0m");
    ui_.appendLine("    F1: Registrar | F2: Modificar | F3: Buscar | F4: Equipos | F5: Usuarios | F6: Deptos");
    ui_.appendLine("    Flechas Arriba/Abajo: Historial de comandos | PgUp/PgDn: Desplazar salida | ESC: Salir");
}

void CommandController::showStats() {
    if (!db_.isOpen()) {
        DbResult res = db_.open();
        ui_.setDbStatus(res.ok, db_.getPath());
        if (!res.ok) {
            ui_.appendError(res.message);
            return;
        }
    }
    InventoryStats s = db_.getStats();
    ui_.appendLine("");
    ui_.appendSuccess("Base de datos activa: " + db_.getPath());
    ui_.appendLine("  Departamentos : " + to_string(s.totalDepartments));
    ui_.appendLine("  Usuarios      : " + to_string(s.totalUsers));
    ui_.appendLine("  Equipos total : " + to_string(s.totalDevices) +
                   "  (Activo: " + to_string(s.devicesActivo) +
                   ", Disponible: " + to_string(s.devicesDisponible) +
                   ", En reparacion: " + to_string(s.devicesReparacion) +
                   ", Baja: " + to_string(s.devicesBaja) + ")");
}

// ==================== INTERACTIVE SHORTCUTS (F1-F3) ====================

void CommandController::interactiveAdd(ActiveEntity entity, const string& initialKey) {
    switch (entity) {
        case ActiveEntity::Devices: addDeviceFlow(initialKey); break;
        case ActiveEntity::Users: addUserFlow(initialKey); break;
        case ActiveEntity::Departments: addDepartmentFlow(initialKey); break;
    }
}

void CommandController::interactiveEdit(ActiveEntity entity, const string& initialKey, const string& passwordFlag) {
    switch (entity) {
        case ActiveEntity::Devices: editDeviceFlow(initialKey); break;
        case ActiveEntity::Users: editUserFlow(initialKey, passwordFlag); break;
        case ActiveEntity::Departments: editDepartmentFlow(initialKey); break;
    }
}

void CommandController::interactiveSearch(ActiveEntity entity, const string& initialQuery) {
    string query = initialQuery;
    if (query.empty()) {
        string label = (entity == ActiveEntity::Devices)
            ? "Buscar equipo (serie/marca/modelo/usuario, Enter=todos)"
            : (entity == ActiveEntity::Users)
                ? "Buscar usuario (adUser/nombre/correo, Enter=todos)"
                : "Buscar departamento (nombre/ID, Enter=todos)";
        PromptResult pr = ui_.promptText(label, "", false);
        if (pr.cancelled) {
            ui_.appendWarning("Busqueda cancelada.");
            return;
        }
        query = pr.value;
    }

    switch (entity) {
        case ActiveEntity::Devices: listDevicesView(query, -1); break;
        case ActiveEntity::Users: listUsersView(query); break;
        case ActiveEntity::Departments: listDepartmentsView(query); break;
    }
}

// ==================== DEPARTMENTS ====================

void CommandController::handleDepartmentCommand(const vector<string>& tokens) {
    if (tokens.size() < 2 || tokens[1] == "-?" || tokens[1] == "-help") {
        ui_.appendLine("Uso: dept -add [nombre] | -list | -search [termino] | -change [id] | -remove [id]");
        return;
    }
    string flag = toLower(tokens[1]);
    if (flag == "-add") {
        string name = (tokens.size() >= 3) ? tokens[2] : "";
        addDepartmentFlow(name);
    } else if (flag == "-list") {
        listDepartmentsView("");
    } else if (flag == "-search") {
        string q = (tokens.size() >= 3) ? tokens[2] : "";
        interactiveSearch(ActiveEntity::Departments, q);
    } else if (flag == "-change") {
        string id = (tokens.size() >= 3) ? tokens[2] : "";
        editDepartmentFlow(id);
    } else if (flag == "-remove") {
        string id = (tokens.size() >= 3) ? tokens[2] : "";
        removeDepartmentFlow(id);
    } else {
        ui_.appendError("Flag no valido para dept: " + tokens[1] + ". Usa 'dept -?'.");
    }
}

void CommandController::addDepartmentFlow(const string& prefillName) {
    string name = prefillName;
    if (name.empty()) {
        PromptResult pr = ui_.promptText("Nombre del departamento", "", true);
        if (pr.cancelled) {
            ui_.appendWarning("Registro de departamento cancelado.");
            return;
        }
        name = pr.value;
    }
    DbResult res = db_.addDepartment(name);
    if (res.ok) ui_.appendSuccess(res.message);
    else ui_.appendError(res.message);
}

void CommandController::editDepartmentFlow(const string& idStr) {
    string rawId = idStr;
    if (rawId.empty()) {
        listDepartmentsView("");
        PromptResult pr = ui_.promptText("ID del departamento a modificar", "", true);
        if (pr.cancelled) {
            ui_.appendWarning("Modificacion cancelada.");
            return;
        }
        rawId = pr.value;
    }
    int id = 0;
    if (!parsePositiveInt(rawId, id)) {
        ui_.appendError("ID de departamento invalido: " + rawId);
        return;
    }
    auto existing = db_.getDepartmentById(id);
    if (!existing) {
        ui_.appendError("No existe departamento con ID " + rawId);
        return;
    }
    PromptResult newName = ui_.promptText("Nuevo nombre del departamento", existing->departmentName, true);
    if (newName.cancelled) {
        ui_.appendWarning("Modificacion cancelada.");
        return;
    }
    DbResult res = db_.updateDepartment(id, newName.value);
    if (res.ok) ui_.appendSuccess(res.message);
    else ui_.appendError(res.message);
}

void CommandController::removeDepartmentFlow(const string& idStr) {
    string rawId = idStr;
    if (rawId.empty()) {
        listDepartmentsView("");
        PromptResult pr = ui_.promptText("ID del departamento a eliminar", "", true);
        if (pr.cancelled) {
            ui_.appendWarning("Eliminacion cancelada.");
            return;
        }
        rawId = pr.value;
    }
    int id = 0;
    if (!parsePositiveInt(rawId, id)) {
        ui_.appendError("ID de departamento invalido: " + rawId);
        return;
    }
    auto existing = db_.getDepartmentById(id);
    if (!existing) {
        ui_.appendError("No existe departamento con ID " + rawId);
        return;
    }
    PromptResult conf = ui_.promptConfirm("Eliminar departamento '" + existing->departmentName + "'?");
    if (conf.cancelled || conf.value != "s") {
        ui_.appendWarning("Eliminacion cancelada.");
        return;
    }
    DbResult res = db_.removeDepartment(id);
    if (res.ok) ui_.appendSuccess(res.message);
    else ui_.appendError(res.message);
}

void CommandController::listDepartmentsView(const string& search) {
    auto list = search.empty() ? db_.listDepartments() : db_.searchDepartments(search);
    if (list.empty()) {
        ui_.appendWarning(search.empty() ? "No hay departamentos registrados." : "Sin resultados para '" + search + "'.");
        return;
    }
    ui_.appendLines(formatDepartmentsTable(list));
}

// ==================== USERS ====================

void CommandController::handleUsersCommand(const vector<string>& tokens) {
    if (tokens.size() < 2 || tokens[1] == "-?" || tokens[1] == "-help") {
        ui_.appendLine("Uso: users -add [adUser] | -list | -search [termino] | -change [adUser|id] [*|x] | -remove [adUser|id]");
        return;
    }
    string flag = toLower(tokens[1]);
    if (flag == "-add") {
        string ad = (tokens.size() >= 3) ? tokens[2] : "";
        addUserFlow(ad);
    } else if (flag == "-list") {
        listUsersView("");
    } else if (flag == "-search") {
        string q = (tokens.size() >= 3) ? tokens[2] : "";
        interactiveSearch(ActiveEntity::Users, q);
    } else if (flag == "-change") {
        string id = (tokens.size() >= 3) ? tokens[2] : "";
        string passFlag = (tokens.size() >= 4) ? tokens[3] : "";
        editUserFlow(id, passFlag);
    } else if (flag == "-remove") {
        string id = (tokens.size() >= 3) ? tokens[2] : "";
        removeUserFlow(id);
    } else {
        ui_.appendError("Flag no valido para users: " + tokens[1] + ". Usa 'users -?'.");
    }
}

void CommandController::addUserFlow(const string& prefillAdUser) {
    auto deps = db_.listDepartments();
    if (deps.empty()) {
        ui_.appendWarning("Primero debes registrar al menos un departamento (ej: dept -add Sistemas).");
        return;
    }

    ui_.appendInfo("Registro de nuevo usuario (ESC para cancelar):");
    User u;

    PromptResult pr = ui_.promptText("Nombre completo", "", true);
    if (pr.cancelled) { ui_.appendWarning("Registro cancelado."); return; }
    u.name = pr.value;

    pr = ui_.promptText("Correo electronico", "", true);
    if (pr.cancelled) { ui_.appendWarning("Registro cancelado."); return; }
    u.mail = pr.value;

    pr = ui_.promptText("MS Teams (usuario/correo)", u.mail, true);
    if (pr.cancelled) { ui_.appendWarning("Registro cancelado."); return; }
    u.msteams = pr.value;

    ui_.appendLines(formatDepartmentsTable(deps));
    while (true) {
        pr = ui_.promptText("ID de departamento", to_string(deps[0].id), true);
        if (pr.cancelled) { ui_.appendWarning("Registro cancelado."); return; }
        int depId = 0;
        if (parsePositiveInt(pr.value, depId) && db_.getDepartmentById(depId).has_value()) {
            u.idDep = depId;
            break;
        }
        ui_.appendError("ID de departamento no valido. Elige uno de la tabla.");
    }

    if (prefillAdUser.empty()) {
        pr = ui_.promptText("Usuario AD (username)", "", true);
        if (pr.cancelled) { ui_.appendWarning("Registro cancelado."); return; }
        u.adUser = pr.value;
    } else {
        u.adUser = prefillAdUser;
    }

    pr = ui_.promptPassword("Contrasena del usuario", true);
    if (pr.cancelled) { ui_.appendWarning("Registro cancelado."); return; }
    u.password = Database::hashPassword(pr.value);

    DbResult res = db_.addUser(u);
    if (res.ok) ui_.appendSuccess(res.message + " (" + u.adUser + ")");
    else ui_.appendError(res.message);
}

void CommandController::editUserFlow(const string& identifier, const string& passFlag) {
    string idKey = identifier;
    if (idKey.empty()) {
        listUsersView("");
        PromptResult pr = ui_.promptText("Usuario AD o ID a modificar", "", true);
        if (pr.cancelled) { ui_.appendWarning("Modificacion cancelada."); return; }
        idKey = pr.value;
    }

    auto existing = db_.getUserByIdOrAd(idKey);
    if (!existing) {
        ui_.appendError("No se encontro usuario: " + idKey);
        return;
    }

    User u = *existing;
    ui_.appendInfo("Editando usuario #" + to_string(u.id) + " (" + u.adUser + "). Enter conserva valor actual.");

    PromptResult pr = ui_.promptText("Nombre completo", u.name, true);
    if (pr.cancelled) { ui_.appendWarning("Modificacion cancelada."); return; }
    u.name = pr.value;

    pr = ui_.promptText("Correo electronico", u.mail, true);
    if (pr.cancelled) { ui_.appendWarning("Modificacion cancelada."); return; }
    u.mail = pr.value;

    pr = ui_.promptText("MS Teams", u.msteams, true);
    if (pr.cancelled) { ui_.appendWarning("Modificacion cancelada."); return; }
    u.msteams = pr.value;

    auto deps = db_.listDepartments();
    ui_.appendLines(formatDepartmentsTable(deps));
    while (true) {
        pr = ui_.promptText("ID de departamento", to_string(u.idDep), true);
        if (pr.cancelled) { ui_.appendWarning("Modificacion cancelada."); return; }
        int depId = 0;
        if (parsePositiveInt(pr.value, depId) && db_.getDepartmentById(depId).has_value()) {
            u.idDep = depId;
            break;
        }
        ui_.appendError("ID de departamento no valido.");
    }

    pr = ui_.promptText("Usuario AD", u.adUser, true);
    if (pr.cancelled) { ui_.appendWarning("Modificacion cancelada."); return; }
    u.adUser = pr.value;

    bool changePass = false;
    if (passFlag == "*") {
        changePass = true;
    } else if (passFlag == "x" || passFlag == "X") {
        changePass = false;
    } else {
        PromptResult c = ui_.promptConfirm("Deseas cambiar la contrasena del usuario?");
        if (c.cancelled) { ui_.appendWarning("Modificacion cancelada."); return; }
        changePass = (c.value == "s");
    }

    if (changePass) {
        pr = ui_.promptPassword("Nueva contrasena", true);
        if (pr.cancelled) { ui_.appendWarning("Modificacion cancelada."); return; }
        u.password = Database::hashPassword(pr.value);
    }

    DbResult res = db_.updateUser(u, changePass);
    if (res.ok) ui_.appendSuccess(res.message);
    else ui_.appendError(res.message);
}

void CommandController::removeUserFlow(const string& identifier) {
    string idKey = identifier;
    if (idKey.empty()) {
        listUsersView("");
        PromptResult pr = ui_.promptText("Usuario AD o ID a eliminar", "", true);
        if (pr.cancelled) { ui_.appendWarning("Eliminacion cancelada."); return; }
        idKey = pr.value;
    }

    auto existing = db_.getUserByIdOrAd(idKey);
    if (!existing) {
        ui_.appendError("No se encontro usuario: " + idKey);
        return;
    }

    PromptResult conf = ui_.promptConfirm("Eliminar usuario '" + existing->name + "' (" + existing->adUser + ")?");
    if (conf.cancelled || conf.value != "s") {
        ui_.appendWarning("Eliminacion cancelada.");
        return;
    }

    DbResult res = db_.removeUser(existing->id);
    if (res.ok) ui_.appendSuccess(res.message);
    else ui_.appendError(res.message);
}

void CommandController::listUsersView(const string& search) {
    auto list = search.empty() ? db_.listUsers() : db_.searchUsers(search);
    if (list.empty()) {
        ui_.appendWarning(search.empty() ? "No hay usuarios registrados." : "Sin usuarios para '" + search + "'.");
        return;
    }
    ui_.appendLines(formatUsersTable(list));
}

// ==================== DEVICES ====================

void CommandController::handleDeviceCommand(const vector<string>& tokens) {
    if (tokens.size() < 2 || tokens[1] == "-?" || tokens[1] == "-help") {
        ui_.appendLine("Uso: device -add [serial] | -list [estado] | -search [termino] | -change [serial|id] | -remove [serial|id]");
        ui_.appendLine("Estados validos: 0=Baja, 1=Activo, 2=Disponible, 3=En reparacion");
        return;
    }
    string flag = toLower(tokens[1]);
    if (flag == "-add") {
        string serial = (tokens.size() >= 3) ? tokens[2] : "";
        addDeviceFlow(serial);
    } else if (flag == "-list") {
        int statusFilter = -1;
        if (tokens.size() >= 3) {
            statusFilter = parseDeviceStatus(tokens[2]);
            if (statusFilter < 0) {
                ui_.appendError("Estado invalido: '" + tokens[2] + "'. Usa: baja(0), activo(1), disponible(2), reparacion(3).");
                return;
            }
        }
        listDevicesView("", statusFilter);
    } else if (flag == "-search") {
        string q = (tokens.size() >= 3) ? tokens[2] : "";
        interactiveSearch(ActiveEntity::Devices, q);
    } else if (flag == "-change") {
        string id = (tokens.size() >= 3) ? tokens[2] : "";
        editDeviceFlow(id);
    } else if (flag == "-remove") {
        string id = (tokens.size() >= 3) ? tokens[2] : "";
        removeDeviceFlow(id);
    } else {
        ui_.appendError("Flag no valido para device: " + tokens[1] + ". Usa 'device -?'.");
    }
}

void CommandController::addDeviceFlow(const string& prefillSerial) {
    ui_.appendInfo("Registro de nuevo equipo (ESC para cancelar):");
    Device d;

    PromptResult pr = ui_.promptText("Marca (ej. Dell, HP, Lenovo)", "", true);
    if (pr.cancelled) { ui_.appendWarning("Registro cancelado."); return; }
    d.brand = pr.value;

    pr = ui_.promptText("Modelo (ej. Latitude 5430)", "", true);
    if (pr.cancelled) { ui_.appendWarning("Registro cancelado."); return; }
    d.model = pr.value;

    if (prefillSerial.empty()) {
        pr = ui_.promptText("Numero de serie", "", true);
        if (pr.cancelled) { ui_.appendWarning("Registro cancelado."); return; }
        d.serial = pr.value;
    } else {
        d.serial = prefillSerial;
    }

    pr = ui_.promptText("Procesador (CPU)", "", true);
    if (pr.cancelled) { ui_.appendWarning("Registro cancelado."); return; }
    d.cpu = pr.value;

    while (true) {
        pr = ui_.promptText("Memoria RAM (GB)", "16", true);
        if (pr.cancelled) { ui_.appendWarning("Registro cancelado."); return; }
        if (parsePositiveInt(pr.value, d.rammem)) break;
        ui_.appendError("Ingresa un numero entero positivo para RAM (GB).");
    }

    while (true) {
        pr = ui_.promptText("Almacenamiento (GB)", "512", true);
        if (pr.cancelled) { ui_.appendWarning("Registro cancelado."); return; }
        if (parsePositiveInt(pr.value, d.stomem)) break;
        ui_.appendError("Ingresa un numero entero positivo para almacenamiento (GB).");
    }

    pr = ui_.promptText("Sistema Operativo (SO)", "Windows 11 Pro", true);
    if (pr.cancelled) { ui_.appendWarning("Registro cancelado."); return; }
    d.so = pr.value;

    while (true) {
        pr = ui_.promptText("Estado (0=Baja, 1=Activo, 2=Disponible, 3=Reparacion)", "2", true);
        if (pr.cancelled) { ui_.appendWarning("Registro cancelado."); return; }
        int st = parseDeviceStatus(pr.value);
        if (st >= 0) {
            d.status = st;
            break;
        }
        ui_.appendError("Estado invalido. Usa 0, 1, 2 o 3.");
    }

    auto users = db_.listUsers();
    if (!users.empty()) {
        ui_.appendLines(formatUsersTable(users));
    }
    while (true) {
        pr = ui_.promptText("ID o adUser asignado (0 = Sin asignar)", "0", true);
        if (pr.cancelled) { ui_.appendWarning("Registro cancelado."); return; }
        if (pr.value == "0") {
            d.idUser = 0;
            break;
        }
        auto u = db_.getUserByIdOrAd(pr.value);
        if (u) {
            d.idUser = u->id;
            break;
        }
        ui_.appendError("Usuario no encontrado. Ingresa un ID/adUser valido o 0.");
    }

    DbResult res = db_.addDevice(d);
    if (res.ok) ui_.appendSuccess(res.message + " (Serie: " + d.serial + ")");
    else ui_.appendError(res.message);
}

void CommandController::editDeviceFlow(const string& identifier) {
    string idKey = identifier;
    if (idKey.empty()) {
        listDevicesView("", -1);
        PromptResult pr = ui_.promptText("ID o Serie del equipo a modificar", "", true);
        if (pr.cancelled) { ui_.appendWarning("Modificacion cancelada."); return; }
        idKey = pr.value;
    }

    auto existing = db_.getDeviceByIdOrSerial(idKey);
    if (!existing) {
        ui_.appendError("No se encontro equipo: " + idKey);
        return;
    }

    Device d = *existing;
    ui_.appendInfo("Editando equipo #" + to_string(d.id) + " (" + d.serial + "). Enter conserva valor actual.");

    PromptResult pr = ui_.promptText("Marca", d.brand, true);
    if (pr.cancelled) { ui_.appendWarning("Modificacion cancelada."); return; }
    d.brand = pr.value;

    pr = ui_.promptText("Modelo", d.model, true);
    if (pr.cancelled) { ui_.appendWarning("Modificacion cancelada."); return; }
    d.model = pr.value;

    pr = ui_.promptText("Numero de serie", d.serial, true);
    if (pr.cancelled) { ui_.appendWarning("Modificacion cancelada."); return; }
    d.serial = pr.value;

    pr = ui_.promptText("Procesador (CPU)", d.cpu, true);
    if (pr.cancelled) { ui_.appendWarning("Modificacion cancelada."); return; }
    d.cpu = pr.value;

    while (true) {
        pr = ui_.promptText("Memoria RAM (GB)", to_string(d.rammem), true);
        if (pr.cancelled) { ui_.appendWarning("Modificacion cancelada."); return; }
        if (parsePositiveInt(pr.value, d.rammem)) break;
        ui_.appendError("Ingresa un entero positivo para RAM.");
    }

    while (true) {
        pr = ui_.promptText("Almacenamiento (GB)", to_string(d.stomem), true);
        if (pr.cancelled) { ui_.appendWarning("Modificacion cancelada."); return; }
        if (parsePositiveInt(pr.value, d.stomem)) break;
        ui_.appendError("Ingresa un entero positivo para almacenamiento.");
    }

    pr = ui_.promptText("Sistema Operativo (SO)", d.so, true);
    if (pr.cancelled) { ui_.appendWarning("Modificacion cancelada."); return; }
    d.so = pr.value;

    while (true) {
        pr = ui_.promptText("Estado (0=Baja, 1=Activo, 2=Disponible, 3=Reparacion)", to_string(d.status), true);
        if (pr.cancelled) { ui_.appendWarning("Modificacion cancelada."); return; }
        int st = parseDeviceStatus(pr.value);
        if (st >= 0) {
            d.status = st;
            break;
        }
        ui_.appendError("Estado invalido. Usa 0, 1, 2 o 3.");
    }

    auto users = db_.listUsers();
    if (!users.empty()) {
        ui_.appendLines(formatUsersTable(users));
    }
    while (true) {
        pr = ui_.promptText("ID o adUser asignado (0 = Sin asignar)", to_string(d.idUser), true);
        if (pr.cancelled) { ui_.appendWarning("Modificacion cancelada."); return; }
        if (pr.value == "0") {
            d.idUser = 0;
            break;
        }
        auto u = db_.getUserByIdOrAd(pr.value);
        if (u) {
            d.idUser = u->id;
            break;
        }
        ui_.appendError("Usuario no encontrado. Ingresa un ID/adUser valido o 0.");
    }

    DbResult res = db_.updateDevice(d);
    if (res.ok) ui_.appendSuccess(res.message);
    else ui_.appendError(res.message);
}

void CommandController::removeDeviceFlow(const string& identifier) {
    string idKey = identifier;
    if (idKey.empty()) {
        listDevicesView("", -1);
        PromptResult pr = ui_.promptText("ID o Serie del equipo a eliminar", "", true);
        if (pr.cancelled) { ui_.appendWarning("Eliminacion cancelada."); return; }
        idKey = pr.value;
    }

    auto existing = db_.getDeviceByIdOrSerial(idKey);
    if (!existing) {
        ui_.appendError("No se encontro equipo: " + idKey);
        return;
    }

    PromptResult conf = ui_.promptConfirm("Eliminar equipo " + existing->brand + " " + existing->model + " [" + existing->serial + "]?");
    if (conf.cancelled || conf.value != "s") {
        ui_.appendWarning("Eliminacion cancelada.");
        return;
    }

    DbResult res = db_.removeDevice(existing->id);
    if (res.ok) ui_.appendSuccess(res.message);
    else ui_.appendError(res.message);
}

void CommandController::listDevicesView(const string& search, int statusFilter) {
    vector<Device> list = search.empty()
        ? db_.listDevices(statusFilter)
        : db_.searchDevices(search);
    if (list.empty()) {
        ui_.appendWarning(search.empty() ? "No hay equipos registrados con ese criterio." : "Sin equipos para '" + search + "'.");
        return;
    }
    ui_.appendLines(formatDevicesTable(list));
}

// ==================== TABLE FORMATTERS ====================

vector<string> CommandController::formatDepartmentsTable(const vector<Department>& list) {
    vector<vector<string>> rows;
    for (const auto& d : list) {
        rows.push_back({to_string(d.id), d.departmentName});
    }
    return TerminalUI::formatTable({"ID", "Departamento"}, rows);
}

vector<string> CommandController::formatUsersTable(const vector<User>& list) {
    vector<vector<string>> rows;
    for (const auto& u : list) {
        rows.push_back({
            to_string(u.id),
            u.adUser,
            u.name,
            u.mail,
            u.msteams,
            u.departmentName,
            u.password.empty() ? "(sin clave)" : "********"
        });
    }
    return TerminalUI::formatTable({"ID", "AD User", "Nombre", "Correo", "MS Teams", "Depto", "Clave"}, rows);
}

vector<string> CommandController::formatDevicesTable(const vector<Device>& list) {
    vector<vector<string>> rows;
    for (const auto& d : list) {
        rows.push_back({
            to_string(d.id),
            deviceStatusToString(d.status),
            d.brand,
            d.model,
            d.serial,
            d.cpu,
            to_string(d.rammem) + "GB",
            to_string(d.stomem) + "GB",
            d.so,
            d.idUser > 0 ? (d.userAd + " (" + d.userName + ")") : "Sin asignar"
        });
    }
    return TerminalUI::formatTable({"ID", "Estado", "Marca", "Modelo", "Serie", "CPU", "RAM", "Disco", "SO", "Usuario"}, rows);
}

// ==================== ONE-SHOT CLI MODE ====================

int CommandController::executeOneShot(const vector<string>& args) {
    if (args.empty()) return 0;
    string cmd = toLower(args[0]);

    if (cmd == "--help" || cmd == "-h" || cmd == "help") {
        cout << "Inventario CLI - Uso directo o interactivo\n\n"
             << "Modo interactivo (recomendado):\n"
             << "  main.exe\n\n"
             << "Modo consulta/comando rapido:\n"
             << "  main.exe status\n"
             << "  main.exe dept -list | -add <nombre> | -search <termino>\n"
             << "  main.exe users -list | -search <termino>\n"
             << "  main.exe device -list [baja|activo|disponible|reparacion] | -search <termino>\n";
        return 0;
    }

    auto printLines = [](const vector<string>& lines) {
        for (const auto& l : lines) {
            cout << l << "\n";
        }
    };

    if (cmd == "status" || cmd == "stats" || cmd == "db") {
        InventoryStats s = db_.getStats();
        cout << "Base de datos: " << db_.getPath() << "\n"
             << "Departamentos: " << s.totalDepartments << "\n"
             << "Usuarios     : " << s.totalUsers << "\n"
             << "Equipos      : " << s.totalDevices
             << " (Activo=" << s.devicesActivo
             << ", Disponible=" << s.devicesDisponible
             << ", Reparacion=" << s.devicesReparacion
             << ", Baja=" << s.devicesBaja << ")\n";
        return 0;
    }

    if (cmd == "dept" && args.size() >= 2) {
        string flag = toLower(args[1]);
        if (flag == "-list") {
            auto list = db_.listDepartments();
            if (list.empty()) { cout << "No hay departamentos registrados.\n"; return 0; }
            printLines(formatDepartmentsTable(list));
            return 0;
        }
        if (flag == "-add" && args.size() >= 3) {
            DbResult res = db_.addDepartment(args[2]);
            cout << res.message << "\n";
            return res.ok ? 0 : 1;
        }
        if (flag == "-search" && args.size() >= 3) {
            auto list = db_.searchDepartments(args[2]);
            if (list.empty()) { cout << "Sin resultados.\n"; return 0; }
            printLines(formatDepartmentsTable(list));
            return 0;
        }
    }

    if ((cmd == "users" || cmd == "user") && args.size() >= 2) {
        string flag = toLower(args[1]);
        if (flag == "-list") {
            auto list = db_.listUsers();
            if (list.empty()) { cout << "No hay usuarios registrados.\n"; return 0; }
            printLines(formatUsersTable(list));
            return 0;
        }
        if (flag == "-search" && args.size() >= 3) {
            auto list = db_.searchUsers(args[2]);
            if (list.empty()) { cout << "Sin resultados.\n"; return 0; }
            printLines(formatUsersTable(list));
            return 0;
        }
    }

    if ((cmd == "device" || cmd == "devices") && args.size() >= 2) {
        string flag = toLower(args[1]);
        if (flag == "-list") {
            int st = -1;
            if (args.size() >= 3) {
                st = parseDeviceStatus(args[2]);
                if (st < 0) {
                    cerr << "Estado invalido: " << args[2] << "\n";
                    return 1;
                }
            }
            auto list = db_.listDevices(st);
            if (list.empty()) { cout << "No hay equipos registrados.\n"; return 0; }
            printLines(formatDevicesTable(list));
            return 0;
        }
        if (flag == "-search" && args.size() >= 3) {
            auto list = db_.searchDevices(args[2]);
            if (list.empty()) { cout << "Sin resultados.\n"; return 0; }
            printLines(formatDevicesTable(list));
            return 0;
        }
    }

    cerr << "Argumentos no soportados en modo rapido. Ejecuta sin argumentos para modo interactivo o usa --help.\n";
    return 1;
}
