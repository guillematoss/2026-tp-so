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