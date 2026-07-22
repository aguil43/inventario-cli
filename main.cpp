#include <iostream>
#include <windows.h>
#include "include/cli.h"

using namespace std;

CONST int X_INPUT = 2;
CONST int Y_INPUT = 29;

int main(){
    clean();
    go_to_xy(X_INPUT, Y_INPUT);

    string input;

    cout << ">  ";
    cin >> input;

    return 0;
}