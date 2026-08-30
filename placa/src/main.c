#include "placa_conexion.h"

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printf("Uso: ./bin/placa [Archivo Config]\n");
        return EXIT_FAILURE;
    }

    char *ruta_config = argv[1];
    inicializar_placa(ruta_config);
    escuchar_conexiones();
    
    finalizar_placa();
    return 0;
}
