#include "../include/cli.h"
#include "../include/commands.h"
#include "../include/db.h"

#include <windows.h>
#include <iostream>
#include <string>
#include <vector>

using namespace std;

int main(int argc, char* argv[]) {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    Database db;
    DbResult openRes = db.open();

    // One-shot non-interactive CLI mode when arguments are passed
    if (argc > 1) {
        if (!openRes.ok) {
            cerr << "[ERROR] " << openRes.message << "\n";
            return 1;
        }
        TerminalUI ui;
        CommandController controller(db, ui);
        vector<string> args;
        for (int i = 1; i < argc; ++i) {
            args.emplace_back(argv[i]);
        }
        return controller.executeOneShot(args);
    }

    // Interactive TUI mode
    TerminalUI ui;
    ui.init();
    ui.setDbStatus(openRes.ok, db.getPath());

    if (openRes.ok) {
        ui.appendSuccess(openRes.message);
        InventoryStats s = db.getStats();
        ui.appendInfo("Resumen: " + to_string(s.totalDevices) + " equipos, " +
                      to_string(s.totalUsers) + " usuarios, " +
                      to_string(s.totalDepartments) + " departamentos.");
    } else {
        ui.appendError(openRes.message);
    }
    ui.appendInfo("Escribe 'help' para ver comandos o usa F1-F6 para gestionar registros.");

    CommandController controller(db, ui);
    string inputBuffer;
    bool running = true;

    ui.render(inputBuffer);

    while (running) {
        KeyAction action = ui.readCommandStep(inputBuffer);
        if (action == KeyAction::None) {
            continue;
        }

        switch (action) {
            case KeyAction::Exit:
                running = false;
                break;

            case KeyAction::Submit: {
                string submitted = inputBuffer;
                inputBuffer.clear();
                if (!submitted.empty()) {
                    ui.appendLine("\033[90m> " + submitted + "\033[0m");
                    running = controller.executeLine(submitted);
                }
                if (running) {
                    ui.render(inputBuffer);
                }
                break;
            }

            case KeyAction::F1_Add:
                controller.interactiveAdd(ui.getEntity());
                ui.render(inputBuffer);
                break;

            case KeyAction::F2_Edit:
                controller.interactiveEdit(ui.getEntity());
                ui.render(inputBuffer);
                break;

            case KeyAction::F3_Search:
                controller.interactiveSearch(ui.getEntity());
                ui.render(inputBuffer);
                break;

            case KeyAction::F4_Devices:
                ui.setEntity(ActiveEntity::Devices);
                ui.appendInfo("Entidad activa: Equipos (F1 Registrar, F2 Modificar, F3 Buscar)");
                ui.render(inputBuffer);
                break;

            case KeyAction::F5_Users:
                ui.setEntity(ActiveEntity::Users);
                ui.appendInfo("Entidad activa: Usuarios (F1 Registrar, F2 Modificar, F3 Buscar)");
                ui.render(inputBuffer);
                break;

            case KeyAction::F6_Departments:
                ui.setEntity(ActiveEntity::Departments);
                ui.appendInfo("Entidad activa: Departamentos (F1 Registrar, F2 Modificar, F3 Buscar)");
                ui.render(inputBuffer);
                break;

            case KeyAction::None:
                break;
        }
    }

    cout << "\033[2J\033[H" << flush;
    return 0;
}
