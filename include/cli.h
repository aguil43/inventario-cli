#ifndef CLI_H
#define CLI_H
#include <string>
#include <vector>

void goToXY(int, int);

void showOptions();

int showRes(int, std::string);

void clean();

void cleanWriteZone();

std::vector<std::string> readPassword();

#endif