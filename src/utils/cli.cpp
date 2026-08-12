#include "../../include/cli.h"
#include <iostream>
#include <Windows.h>
#include <vector>
#include <conio.h>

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
    cout << "\033[7;32m F1 \033[0m \033[32m Registrar    ";
    cout << "\033[7;32m F2 \033[0m \033[32m Modificar    ";
    cout << "\033[7;32m F3 \033[0m \033[32m Buscar            ";
    cout << "\033[7;32m F5 \033[0m \033[32m Equipos     ";
    cout << "\033[7;32m F5 \033[0m \033[32m Usuarios     ";
    cout << "\033[7;32m ESC \033[0m \033[32m Salir     ";
}

int showRes(int pos, string msg){
    goToXY(2, pos);
    cout << msg << endl;
    return pos + 1;
}

void clean(){
    system("cls");
}

void cleanWriteZone(){
    goToXY(2, 27);
    cout << "\033[K";
    goToXY(0, 28);
    cout << "\033[K";
}

vector<string> readPassword(){
    string res;
    string hidden;
    bool isEnded = false;

    cout << "Password > ";

    while(!isEnded){
        if(_kbhit()){
            char key = _getch();
            if(key == 8){
                if(!res.empty()){
                    res.pop_back();
                    cout << "\b \b";
                    hidden.pop_back();
                }
            }else if(key == 13){
                isEnded = true;
            }else{
                res += key;
                hidden += "*";
                cout << "*";
            }
        }
    }
    return {res, hidden};
}