#include "../include/db.h"
#include <sqlite3.h>
#include <iostream>

using namespace std;

sqlite3* db;

string makeConnection(){
    int exit = sqlite3_open("../db/company.sqlite3", &db);
    string res;

    if(exit){
        res = sqlite3_errmsg(db) + string(": Error al abir la base de datos");
    }else{
        res = "Base de datos abierta correctamente";
    }

    sqlite3_close(db);
    return res;
}