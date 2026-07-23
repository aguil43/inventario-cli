#include "../include/db.h"
#include <sqlite3.h>
#include <iostream>

using namespace std;

sqlite3* db;

int makeConnection(){
    int exit = sqlite3_open("db/company.sqlite3", &db);

    if(exit){
        cerr << "Error al abir la base de datos: " << sqlite3_errmsg(db) << endl;
        return (1);
    }else{
        cout << "Base de datps abierta correctamente" << endl;
    }

    sqlite3_close(db);
    return(0);
}