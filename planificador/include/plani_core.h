#ifndef PLANI_CORE_H_
#define PLANI_CORE_H_
//lucas(2/9): surge por el tema de que estamos limitado por el grado de
//multiprogramacion de config, y justamente podemos tener mas de un core que me afecta al estado EXEC (se debe de contabilizar tmb)

#include "plani_cola.h"

//lucas(2/9):el mutex_envio existe pq DOS hilos escriben
//al socket de datos del core: el cortoo plazo (ENVIAR_JOB) y el hilo que
//atiende sus pedidos (ponele como: RESPUESTA_ALLOC, RESPUESTA_INIT_JOB...)
typedef struct {
    uint32_t id_core;
    int socket_datos;
    int socket_interrupcion;
    t_job *job_en_ejecucion;//NULL = core libree
    pthread_mutex_t mutex_envio;
} t_core_informacion;

extern t_list *cores_conectados;
extern pthread_mutex_t mutex_cores;

void inicializar_cores(void);

void registrar_core(uint32_t id_core, int socket_datos);
void registrar_socket_interrupcion(uint32_t id_core, int socket_interrupcion);

t_core_informacion *core_por_id(uint32_t id_core);
t_core_informacion *core_por_socket(int socket_datos);
t_core_informacion *algun_core_libre(void);

void liberar_core(t_core_informacion *core);
uint32_t contar_jobs_en_sistema(void); //lucas(2/9): READY + EXEC + BLOCK (para el grado de multiprogramacion)

#endif