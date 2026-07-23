#include "../../include/cli.h"
#include <iostream>
#include <Windows.h>

using namespace std;

void goToXY(int x, int y){
    HANDLE hCon = GetStdHandle(STD_OUTPUT_HANDLE);
    COORD dwPos;
    
    dwPos.X = static_cast<SHORT>(x);
    dwPos.Y = static_cast<SHORT>(y);

    SetConsoleCursorPosition(hCon, dwPos);
}

void showOptions(){
    goToXY(2, 28);
    cout << "\033[7;32m Hola mundo \033[0m \033[32m Hola mundo";
}

void clean(){
    system("cls");
}