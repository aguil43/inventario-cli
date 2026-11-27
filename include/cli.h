#ifndef CLI_H
#define CLI_H

#include <string>
#include <vector>

enum class ActiveEntity {
    Devices = 0,
    Users = 1,
    Departments = 2
};

enum class KeyAction {
    None,
    Submit,
    Exit,
    F1_Add,
    F2_Edit,
    F3_Search,
    F4_Devices,
    F5_Users,
    F6_Departments
};

struct PromptResult {
    bool cancelled = false;
    std::string value;
};

class TerminalUI {
public:
    TerminalUI();

    void init();
    void clearLog();
    void appendLine(const std::string& line);
    void appendLines(const std::vector<std::string>& lines);
    void appendInfo(const std::string& msg);
    void appendSuccess(const std::string& msg);
    void appendError(const std::string& msg);
    void appendWarning(const std::string& msg);

    void setEntity(ActiveEntity entity);
    ActiveEntity getEntity() const;
    void setDbStatus(bool connected, const std::string& path);

    void render(const std::string& currentInput);

    // Non-blocking / interactive main input loop step
    KeyAction readCommandStep(std::string& inputBuffer);

    // Interactive form helpers (ESC cancels)
    PromptResult promptText(const std::string& label, const std::string& defaultVal = "", bool required = true);
    PromptResult promptPassword(const std::string& label, bool required = true);
    PromptResult promptConfirm(const std::string& question);

    // Table formatting helper
    static std::vector<std::string> formatTable(
        const std::vector<std::string>& headers,
        const std::vector<std::vector<std::string>>& rows
    );

private:
    std::vector<std::string> logLines_;
    std::vector<std::string> commandHistory_;
    int historyIndex_ = -1;
    int scrollOffset_ = 0; // 0 = pinned to bottom
    ActiveEntity entity_ = ActiveEntity::Devices;
    bool dbConnected_ = false;
    std::string dbPath_;

    int width_ = 120;
    int height_ = 30;

    void refreshDimensions();
    void goToXY(int x, int y) const;
    void drawHeader() const;
    void drawLogArea() const;
    void drawInputBar(const std::string& currentInput) const;
    void drawFooter() const;

    static std::string entityLabel(ActiveEntity e);
    static std::string truncatePlain(const std::string& text, size_t maxWidth);
};

#endif
