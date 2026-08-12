#include <iostream>
#include <windows.h>
#include <conio.h>
#include <vector>
#include "../include/cli.h"
#include "../include/db.h"

using namespace std;

// Constantes de la posicion que va a tomar el input donde escribe el usuarios
CONST int X_INPUT = 2;
CONST int Y_INPUT = 27;
int pos = 1;
string password;

string input;
bool registrySelected = false; // Falso para modificar equipos, verdadero para usuarios
bool exitSignal = false;
bool commandEnded = false;

void showInput();
void inputProcessor();
bool readPressedKeys();

int main(){
    clean();
    showInput();

    while(!exitSignal){
        if(commandEnded){
            cleanWriteZone();
            pos = showRes(pos-2, "> " + input) + 1;
            input.clear();
            commandEnded = false;
            showInput();
        }

        if(readPressedKeys()){
            inputProcessor();
        }
    }

    return 0;
}

// FIXME: Hacer que al hacer enter no se desplace hacia arriba los comandos y el input siga apareciendo en la posicion inferior
void showInput(){
    showOptions();
    goToXY(X_INPUT, Y_INPUT);


    cout << ">  ";
}

bool readPressedKeys(){

    if(_kbhit()){
        char key = _getch();
        if(key == 27){
            cleanWriteZone();
            exitSignal = true;
            pos = showRes(pos, "Exiting...");
        }else if(key == 13){
            //cout << "\n";
            commandEnded = true;
            return true;
        }else if(key == 8){
            if(!input.empty()){
                input.pop_back();
                cout << "\b \b";
            }
        }else if(key == 0 || key == 224){
            int func = _getch();
            if(func == 62){
                registrySelected = false; // Equipos seleccionados
                pos = showRes(pos, "Devices selected");
            }else if(func == 63){
                registrySelected = true; // Usuarios seleccionados
                pos = showRes(pos, "Users selected");
            }
        }else{
            input += key;
            cout << key;
        }
    }
    return false;
}

void inputProcessor(){

    if(input == "db"){
        pos = showRes(pos+1, makeConnection());
    }else if(input == "exit"){
        pos = showRes(pos, "Exiting...");
        exitSignal = true;
    }else if(input == "user"){
        pos = showRes(pos, []() -> string{
            goToXY(2, pos);
            vector<string> passwd = readPassword();
            password = passwd[0];  
            return "Passwd > " + passwd[1];
        }());
    }
}

// Commands with flags
// sintaxis: [command] {flag} (info) {flag} (info)
/*
* Command: users
* flags:
*       -add: add user in the system (one param after flag)
*           users -add {username}
*       -search: search user using her username (one param after flag)
*           users -search {username}
*       -remove: remove user name using her username (one param after flag)
*           users -remove {username}
*       -change: change info of an user (two possible params after flag)
*           users -change {username} {* or x (to select change or no change password)}
*               - * to change pasword
*               - x don't change password
*       -list: list all users in the system (whitout params after flag)
*           users -list
*       - ?: show help for this flag
*           users -?
*
* Command: device
* flags:
*       -add
*       -search
*       -change
*       -remove
*       - ?
*/