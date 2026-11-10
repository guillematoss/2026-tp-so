#include "storage_conexion.h"

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printf("Uso: ./bin/storage [Archivo Config]\n");
        return EXIT_FAILURE;
    }

    char *ruta_config = argv[1];
    inicializar_storage(ruta_config);

    if (!inicializar_filesystem() || !inicializar_journal()) {
        finalizar_storage();
        return EXIT_FAILURE;
    }

    pthread_t hilo_consola;
    pthread_create(&hilo_consola, NULL, iniciar_consola, NULL);
    pthread_detach(hilo_consola);

    escuchar_planificador();

    finalizar_storage();

    return EXIT_SUCCESS;
}


//Chequear lo de la función de la conexión que pasó franco
//Chequear que esten todos los logs minimos obligatorios y que sean correctos