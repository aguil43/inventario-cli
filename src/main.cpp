#include <iostream>
#include <windows.h>
#include "../include/cli.h"
#include "../include/db.h"

using namespace std;

// Constantes de la posicion que va a tomar el input donde escribe el usuarios
CONST int X_INPUT = 2;
CONST int Y_INPUT = 27;

string input;

void showInput();
void inputProcessor();

int main(){
    clean();

    while(input != "exit"){
        showInput();
    }

    clean();
    return 0;
}

// FIXME: Hacer que al hacer enter no se desplace hacia arriba los comandos y el input siga apareciendo en la posicion inferior
void showInput(){
    showOptions();
    goToXY(X_INPUT, Y_INPUT);


    cout << ">  ";
    cin >> input;

    inputProcessor();
}

void inputProcessor(){
    if(input == "db"){
        makeConnection();
    }
}