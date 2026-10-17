#include "storage_conexion.h"

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printf("Uso: ./bin/storage [Archivo Config]\n");
        return EXIT_FAILURE;
    }

    char *ruta_config = argv[1];
    inicializar_storage(ruta_config);

    escuchar_planificador();

    finalizar_storage();

    return EXIT_SUCCESS;
}


//Chequear otra vez lo último agregado
//Chequear tamaño de bloque, por que long y no int en leer_entrada_fat de storage_filesystem.c
//Quedé por la 4ta fase