#ifndef COMMANDS_H
#define COMMANDS_H

#include "cli.h"
#include "db.h"
#include <string>
#include <vector>

class CommandController {
public:
    CommandController(Database& db, TerminalUI& ui);

    // Execute a command line inside the interactive TUI. Returns false if user requested exit.
    bool executeLine(const std::string& line);

    // Guided interactive flows triggered by F1/F2/F3 or incomplete commands
    void interactiveAdd(ActiveEntity entity, const std::string& initialKey = "");
    void interactiveEdit(ActiveEntity entity, const std::string& initialKey = "", const std::string& passwordFlag = "");
    void interactiveSearch(ActiveEntity entity, const std::string& initialQuery = "");

    // One-shot non-interactive CLI mode (for scripting / quick queries via argc/argv)
    int executeOneShot(const std::vector<std::string>& args);

    static std::vector<std::string> tokenize(const std::string& line);

private:
    Database& db_;
    TerminalUI& ui_;

    void showGeneralHelp();
    void showStats();

    // Entity command dispatchers
    void handleDepartmentCommand(const std::vector<std::string>& tokens);
    void handleUsersCommand(const std::vector<std::string>& tokens);
    void handleDeviceCommand(const std::vector<std::string>& tokens);

    // Interactive CRUD helpers
    void addDepartmentFlow(const std::string& prefillName = "");
    void editDepartmentFlow(const std::string& idStr = "");
    void removeDepartmentFlow(const std::string& idStr = "");
    void listDepartmentsView(const std::string& search = "");

    void addUserFlow(const std::string& prefillAdUser = "");
    void editUserFlow(const std::string& identifier = "", const std::string& passFlag = "");
    void removeUserFlow(const std::string& identifier = "");
    void listUsersView(const std::string& search = "");

    void addDeviceFlow(const std::string& prefillSerial = "");
    void editDeviceFlow(const std::string& identifier = "");
    void removeDeviceFlow(const std::string& identifier = "");
    void listDevicesView(const std::string& search = "", int statusFilter = -1);

    // Formatting helpers
    static std::vector<std::string> formatDepartmentsTable(const std::vector<Department>& list);
    static std::vector<std::string> formatUsersTable(const std::vector<User>& list);
    static std::vector<std::string> formatDevicesTable(const std::vector<Device>& list);
};

#endif
