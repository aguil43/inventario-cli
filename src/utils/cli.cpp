#include "../../include/cli.h"

#include <windows.h>
#include <conio.h>
#include <algorithm>
#include <iostream>
#include <sstream>

using namespace std;

namespace {

// Count printable characters ignoring ANSI escape sequences
size_t visibleLength(const string& s) {
    size_t len = 0;
    bool inEsc = false;
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == 0x1B) {
            inEsc = true;
            continue;
        }
        if (inEsc) {
            if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) {
                inEsc = false;
            }
            continue;
        }
        // Skip UTF-8 continuation bytes
        if ((c & 0xC0) != 0x80) {
            ++len;
        }
    }
    return len;
}

string clipAnsiLine(const string& s, size_t maxVisible) {
    string out;
    size_t vis = 0;
    bool inEsc = false;
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == 0x1B) {
            inEsc = true;
            out.push_back(static_cast<char>(c));
            continue;
        }
        if (inEsc) {
            out.push_back(static_cast<char>(c));
            if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) {
                inEsc = false;
            }
            continue;
        }
        if ((c & 0xC0) != 0x80) {
            if (vis >= maxVisible) {
                out += "\033[0m";
                break;
            }
            ++vis;
        }
        out.push_back(static_cast<char>(c));
    }
    return out;
}

} // namespace

TerminalUI::TerminalUI() = default;

void TerminalUI::init() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (GetConsoleMode(hOut, &mode)) {
        SetConsoleMode(hOut, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }

    refreshDimensions();
    cout << "\033[2J\033[H" << flush;
}

void TerminalUI::refreshDimensions() {
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (GetConsoleScreenBufferInfo(hOut, &csbi)) {
        int w = csbi.srWindow.Right - csbi.srWindow.Left + 1;
        int h = csbi.srWindow.Bottom - csbi.srWindow.Top + 1;
        if (w >= 60) width_ = w;
        if (h >= 12) height_ = h;
    }
}

void TerminalUI::goToXY(int x, int y) const {
    HANDLE hCon = GetStdHandle(STD_OUTPUT_HANDLE);
    COORD dwPos;
    dwPos.X = static_cast<SHORT>(max(0, x));
    dwPos.Y = static_cast<SHORT>(max(0, y));
    SetConsoleCursorPosition(hCon, dwPos);
}

void TerminalUI::clearLog() {
    logLines_.clear();
    scrollOffset_ = 0;
}

void TerminalUI::appendLine(const string& line) {
    istringstream iss(line);
    string part;
    if (line.empty()) {
        logLines_.push_back("");
    } else {
        while (getline(iss, part)) {
            if (!part.empty() && part.back() == '\r') part.pop_back();
            logLines_.push_back(part);
        }
    }
    constexpr size_t MAX_LOG = 500;
    if (logLines_.size() > MAX_LOG) {
        logLines_.erase(logLines_.begin(), logLines_.begin() + (logLines_.size() - MAX_LOG));
    }
    scrollOffset_ = 0;
}

void TerminalUI::appendLines(const vector<string>& lines) {
    for (const auto& l : lines) {
        appendLine(l);
    }
}

void TerminalUI::appendInfo(const string& msg) {
    appendLine("\033[36m[INFO]\033[0m " + msg);
}

void TerminalUI::appendSuccess(const string& msg) {
    appendLine("\033[32m[OK]\033[0m " + msg);
}

void TerminalUI::appendError(const string& msg) {
    appendLine("\033[31m[ERROR]\033[0m " + msg);
}

void TerminalUI::appendWarning(const string& msg) {
    appendLine("\033[33m[AVISO]\033[0m " + msg);
}

void TerminalUI::setEntity(ActiveEntity entity) {
    entity_ = entity;
}

ActiveEntity TerminalUI::getEntity() const {
    return entity_;
}

void TerminalUI::setDbStatus(bool connected, const string& path) {
    dbConnected_ = connected;
    dbPath_ = path;
}

string TerminalUI::entityLabel(ActiveEntity e) {
    switch (e) {
        case ActiveEntity::Devices: return "Equipos";
        case ActiveEntity::Users: return "Usuarios";
        case ActiveEntity::Departments: return "Departamentos";
    }
    return "Equipos";
}

string TerminalUI::truncatePlain(const string& text, size_t maxWidth) {
    if (maxWidth == 0) return "";
    if (text.size() <= maxWidth) return text;
    if (maxWidth <= 3) return text.substr(0, maxWidth);
    return text.substr(0, maxWidth - 3) + "...";
}

void TerminalUI::drawHeader() const {
    goToXY(0, 0);
    string dbTag = dbConnected_ ? "\033[32mDB: OK\033[0m" : "\033[31mDB: DESCONECTADA\033[0m";
    string header = "\033[1;37;44m INVENTARIO CLI \033[0m  Entidad activa: \033[1;33m[" + entityLabel(entity_) + "]\033[0m  |  " + dbTag + "  |  Escribe \033[36mhelp\033[0m para comandos";
    cout << clipAnsiLine(header, static_cast<size_t>(width_ - 1)) << "\033[K";

    goToXY(0, 1);
    cout << "\033[90m" << string(max(1, width_ - 1), '-') << "\033[0m\033[K";
}

void TerminalUI::drawLogArea() const {
    int logTop = 2;
    int logBottom = height_ - 4;
    int visibleRows = max(1, logBottom - logTop + 1);

    int total = static_cast<int>(logLines_.size());
    int maxOffset = max(0, total - visibleRows);
    int effectiveOffset = min(scrollOffset_, maxOffset);
    int endIdx = total - effectiveOffset;
    int startIdx = max(0, endIdx - visibleRows);

    for (int row = 0; row < visibleRows; ++row) {
        goToXY(0, logTop + row);
        int idx = startIdx + row;
        if (idx < endIdx) {
            cout << " " << clipAnsiLine(logLines_[idx], static_cast<size_t>(max(1, width_ - 2))) << "\033[0m\033[K";
        } else {
            cout << "\033[K";
        }
    }

    goToXY(0, height_ - 3);
    if (effectiveOffset > 0) {
        string hint = " [Historial desplazado +" + to_string(effectiveOffset) + " lineas | PgUp/PgDn] ";
        int dashes = max(0, width_ - 1 - static_cast<int>(hint.size()));
        cout << "\033[90m" << string(dashes / 2, '-') << "\033[33m" << hint << "\033[90m" << string(dashes - dashes / 2, '-') << "\033[0m\033[K";
    } else {
        cout << "\033[90m" << string(max(1, width_ - 1), '-') << "\033[0m\033[K";
    }
}

void TerminalUI::drawInputBar(const string& currentInput) const {
    goToXY(0, height_ - 2);
    string prompt = " \033[1;32m>\033[0m ";
    size_t maxInputChars = static_cast<size_t>(max(10, width_ - 6));
    string shown = currentInput;
    if (shown.size() > maxInputChars) {
        shown = shown.substr(shown.size() - maxInputChars);
    }
    cout << prompt << shown << "\033[K";
}

void TerminalUI::drawFooter() const {
    goToXY(0, height_ - 1);
    auto badge = [](const string& key, const string& label, bool active) {
        if (active) {
            return "\033[7;33m " + key + " \033[0m \033[1;33m" + label + "\033[0m  ";
        }
        return "\033[7;32m " + key + " \033[0m \033[32m" + label + "\033[0m  ";
    };

    string footer = " " +
        badge("F1", "Registrar", false) +
        badge("F2", "Modificar", false) +
        badge("F3", "Buscar", false) +
        badge("F4", "Equipos", entity_ == ActiveEntity::Devices) +
        badge("F5", "Usuarios", entity_ == ActiveEntity::Users) +
        badge("F6", "Deptos", entity_ == ActiveEntity::Departments) +
        badge("ESC", "Salir", false);

    cout << clipAnsiLine(footer, static_cast<size_t>(width_ - 1)) << "\033[K";
}

void TerminalUI::render(const string& currentInput) {
    refreshDimensions();
    cout << "\033[?25l"; // hide cursor during redraw
    drawHeader();
    drawLogArea();
    drawFooter();
    drawInputBar(currentInput);

    size_t maxInputChars = static_cast<size_t>(max(10, width_ - 6));
    size_t cursorOffset = min(currentInput.size(), maxInputChars);
    goToXY(3 + static_cast<int>(cursorOffset), height_ - 2);
    cout << "\033[?25h" << flush; // show cursor
}

KeyAction TerminalUI::readCommandStep(string& inputBuffer) {
    if (!_kbhit()) {
        Sleep(15);
        return KeyAction::None;
    }

    int key = _getch();
    if (key == 27) { // ESC
        return KeyAction::Exit;
    }
    if (key == 13) { // Enter
        if (!inputBuffer.empty()) {
            if (commandHistory_.empty() || commandHistory_.back() != inputBuffer) {
                commandHistory_.push_back(inputBuffer);
            }
            historyIndex_ = -1;
        }
        return KeyAction::Submit;
    }
    if (key == 8) { // Backspace
        if (!inputBuffer.empty()) {
            inputBuffer.pop_back();
            drawInputBar(inputBuffer);
            size_t maxInputChars = static_cast<size_t>(max(10, width_ - 6));
            goToXY(3 + static_cast<int>(min(inputBuffer.size(), maxInputChars)), height_ - 2);
            cout << flush;
        }
        return KeyAction::None;
    }
    if (key == 0 || key == 224) {
        int ext = _getch();
        if (ext == 59) return KeyAction::F1_Add;
        if (ext == 60) return KeyAction::F2_Edit;
        if (ext == 61) return KeyAction::F3_Search;
        if (ext == 62) return KeyAction::F4_Devices;
        if (ext == 63) return KeyAction::F5_Users;
        if (ext == 64) return KeyAction::F6_Departments;

        if (ext == 72) { // Up arrow - command history
            if (!commandHistory_.empty()) {
                if (historyIndex_ == -1) {
                    historyIndex_ = static_cast<int>(commandHistory_.size()) - 1;
                } else if (historyIndex_ > 0) {
                    --historyIndex_;
                }
                inputBuffer = commandHistory_[historyIndex_];
                render(inputBuffer);
            }
            return KeyAction::None;
        }
        if (ext == 80) { // Down arrow - command history
            if (historyIndex_ != -1) {
                if (historyIndex_ < static_cast<int>(commandHistory_.size()) - 1) {
                    ++historyIndex_;
                    inputBuffer = commandHistory_[historyIndex_];
                } else {
                    historyIndex_ = -1;
                    inputBuffer.clear();
                }
                render(inputBuffer);
            }
            return KeyAction::None;
        }
        if (ext == 73) { // PageUp
            scrollOffset_ += 5;
            render(inputBuffer);
            return KeyAction::None;
        }
        if (ext == 81) { // PageDown
            scrollOffset_ = max(0, scrollOffset_ - 5);
            render(inputBuffer);
            return KeyAction::None;
        }
        return KeyAction::None;
    }

    if (key >= 32 && key <= 126) {
        inputBuffer.push_back(static_cast<char>(key));
        drawInputBar(inputBuffer);
        size_t maxInputChars = static_cast<size_t>(max(10, width_ - 6));
        goToXY(3 + static_cast<int>(min(inputBuffer.size(), maxInputChars)), height_ - 2);
        cout << flush;
    }
    return KeyAction::None;
}

PromptResult TerminalUI::promptText(const string& label, const string& defaultVal, bool required) {
    string value;
    string promptDisplay = label;
    if (!defaultVal.empty()) {
        promptDisplay += " [" + defaultVal + "]";
    }
    promptDisplay += ": ";

    while (true) {
        refreshDimensions();
        cout << "\033[?25l";
        drawHeader();
        drawLogArea();
        goToXY(0, height_ - 1);
        cout << " \033[7;36m ENTER \033[0m \033[36mConfirmar\033[0m   \033[7;31m ESC \033[0m \033[31mCancelar\033[0m\033[K";

        goToXY(0, height_ - 2);
        string line = " \033[1;33m?\033[0m " + promptDisplay + value;
        cout << clipAnsiLine(line, static_cast<size_t>(width_ - 2)) << "\033[K";
        int cursorX = min(width_ - 2, static_cast<int>(visibleLength(line)));
        goToXY(cursorX, height_ - 2);
        cout << "\033[?25h" << flush;

        int key = _getch();
        if (key == 27) {
            return {true, ""};
        }
        if (key == 13) {
            if (value.empty() && !defaultVal.empty()) {
                return {false, defaultVal};
            }
            if (value.empty() && required) {
                appendWarning("El campo \"" + label + "\" es obligatorio (ESC para cancelar).");
                continue;
            }
            return {false, value};
        }
        if (key == 8) {
            if (!value.empty()) value.pop_back();
            continue;
        }
        if (key == 0 || key == 224) {
            (void)_getch();
            continue;
        }
        if (key >= 32 && key <= 126) {
            value.push_back(static_cast<char>(key));
        }
    }
}

PromptResult TerminalUI::promptPassword(const string& label, bool required) {
    string value;
    string promptDisplay = label + ": ";

    while (true) {
        refreshDimensions();
        cout << "\033[?25l";
        drawHeader();
        drawLogArea();
        goToXY(0, height_ - 1);
        cout << " \033[7;36m ENTER \033[0m \033[36mConfirmar\033[0m   \033[7;31m ESC \033[0m \033[31mCancelar\033[0m\033[K";

        goToXY(0, height_ - 2);
        string masked(value.size(), '*');
        string line = " \033[1;35m*\033[0m " + promptDisplay + masked;
        cout << clipAnsiLine(line, static_cast<size_t>(width_ - 2)) << "\033[K";
        int cursorX = min(width_ - 2, static_cast<int>(visibleLength(line)));
        goToXY(cursorX, height_ - 2);
        cout << "\033[?25h" << flush;

        int key = _getch();
        if (key == 27) {
            return {true, ""};
        }
        if (key == 13) {
            if (value.empty() && required) {
                appendWarning("La contrasena no puede estar vacia (ESC para cancelar).");
                continue;
            }
            return {false, value};
        }
        if (key == 8) {
            if (!value.empty()) value.pop_back();
            continue;
        }
        if (key == 0 || key == 224) {
            (void)_getch();
            continue;
        }
        if (key >= 32 && key <= 126) {
            value.push_back(static_cast<char>(key));
        }
    }
}

PromptResult TerminalUI::promptConfirm(const string& question) {
    PromptResult res = promptText(question + " (s/n)", "n", false);
    if (res.cancelled) return res;
    string v = res.value;
    transform(v.begin(), v.end(), v.begin(), [](unsigned char c) { return static_cast<char>(tolower(c)); });
    bool yes = (v == "s" || v == "si" || v == "y" || v == "yes");
    return {false, yes ? "s" : "n"};
}

vector<string> TerminalUI::formatTable(
    const vector<string>& headers,
    const vector<vector<string>>& rows
) {
    vector<string> out;
    if (headers.empty()) return out;

    size_t cols = headers.size();
    vector<size_t> widths(cols, 0);
    for (size_t c = 0; c < cols; ++c) {
        widths[c] = max(widths[c], headers[c].size());
    }
    for (const auto& r : rows) {
        for (size_t c = 0; c < min(cols, r.size()); ++c) {
            widths[c] = max(widths[c], min<size_t>(r[c].size(), 28));
        }
    }

    auto makeSep = [&]() {
        string sep = "+";
        for (size_t w : widths) {
            sep += string(w + 2, '-') + "+";
        }
        return sep;
    };

    auto makeRow = [&](const vector<string>& cells, bool isHeader) {
        string line = "|";
        for (size_t c = 0; c < cols; ++c) {
            string val = (c < cells.size()) ? truncatePlain(cells[c], 28) : "";
            size_t pad = (widths[c] > val.size()) ? (widths[c] - val.size()) : 0;
            if (isHeader) {
                line += " \033[1;36m" + val + "\033[0m" + string(pad, ' ') + " |";
            } else {
                line += " " + val + string(pad, ' ') + " |";
            }
        }
        return line;
    };

    string sep = makeSep();
    out.push_back(sep);
    out.push_back(makeRow(headers, true));
    out.push_back(sep);
    for (const auto& r : rows) {
        out.push_back(makeRow(r, false));
    }
    out.push_back(sep);
    return out;
}
