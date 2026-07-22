#include "../../include/cli.h"
#include <iostream>
#include <Windows.h>

using namespace std;

void go_to_xy(int x, int y){
    HANDLE hCon = GetStdHandle(STD_OUTPUT_HANDLE);
    COORD dwPos;
    
    dwPos.X = static_cast<SHORT>(x);
    dwPos.Y = static_cast<SHORT>(y);

    SetConsoleCursorPosition(hCon, dwPos);
}

void clean(){
    system("cls");
}