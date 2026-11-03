#include "placa_conexion.h"
#include "placa_consola.h"

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printf("Uso: ./bin/placa [Archivo Config]\n");
        return EXIT_FAILURE;
    }

    char *ruta_config = argv[1];
    inicializar_placa(ruta_config);

    pthread_t hilo_consola;
    pthread_create(&hilo_consola, NULL, iniciar_consola, NULL);
    pthread_detach(hilo_consola);

    escuchar_conexiones();
    
    finalizar_placa();
    return 0;
}
