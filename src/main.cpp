#include <iostream>
#include <windows.h>
#include <conio.h>
#include "../include/cli.h"
#include "../include/db.h"

using namespace std;

// Constantes de la posicion que va a tomar el input donde escribe el usuarios
CONST int X_INPUT = 2;
CONST int Y_INPUT = 27;

string input;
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
            clean();
            input.clear();
            commandEnded = false;
            showInput();
        }

        if(readPressedKeys()){
            inputProcessor();
        }
    }

    clean();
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
            exitSignal = true;
        }else if(key == 13){
            cout << "\n";
            commandEnded = true;
            return true;
        }else if(key == 8){
            if(!input.empty()){
                input.pop_back();
                cout << "\b \b";
            }
        }else{
            input += key;
            cout << key;
        }
    }
    return false;
}

void inputProcessor(){
    cout << input;

    if(input == "db"){
        makeConnection();
    }else if(input == "exit"){
        exitSignal = true;
    }
}