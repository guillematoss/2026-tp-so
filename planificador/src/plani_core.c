#include "plani_core.h"
//lucas(2/9): enfocado en el manejo de lista de cores conectadas, es una cola mas pero de cores
//misma logica que con los jobs pero enfocado en los cores conectados basicamente, enfocado para hacer la planificacion

t_list *cores_conectados = NULL;
pthread_mutex_t mutex_cores = PTHREAD_MUTEX_INITIALIZER;

void inicializar_cores(void) {
    cores_conectados = list_create(); //lucas(2/9): para tener un segumiento de los cores
}

void registrar_core(uint32_t id_core, int socket_datos) {
    t_core_informacion *core = calloc(1, sizeof(t_core_informacion)); //lucas(2/9): para evitar tener campos sin inicializar, calloc god
    core->id_core = id_core;
    core->socket_datos = socket_datos;
    core->socket_interrupcion = -1;
    core->job_en_ejecucion = NULL;
    pthread_mutex_init(&core->mutex_envio, NULL);

    pthread_mutex_lock(&mutex_cores);
    list_add(cores_conectados, core);
    pthread_mutex_unlock(&mutex_cores);
    sem_post(&sem_replanificar);
}

void registrar_socket_interrupcion(uint32_t id_core, int socket_interrupcion) {
    t_core_informacion *core = core_por_id(id_core);
    if (core != NULL) core->socket_interrupcion = socket_interrupcion;
}


static uint32_t id_buscado = 0;
static int socket_buscado = -1; //lucas(2/9): inicializamos, no podemos usar 0, asi que le meto -1 pq es immposible que exista

static bool coincide_el_id_buscado(void *elemento) { //lucas(2/9): aux para busqueda
    t_core_informacion *core = elemento;
    return core->id_core == id_buscado && core->socket_datos != -1; //lucas(2/9): para descartar los caidos
}

static bool coincide_el_socket_buscado(void *elemento) {
    return ((t_core_informacion *)elemento)->socket_datos == socket_buscado; //por las duds el casteo
}

t_core_informacion *core_por_id(uint32_t id_core) {
    pthread_mutex_lock(&mutex_cores);
    id_buscado = id_core;
    t_core_informacion *encontrado = list_find(cores_conectados, coincide_el_id_buscado);
    pthread_mutex_unlock(&mutex_cores);
    return encontrado;
}

t_core_informacion *core_por_socket(int socket_datos) {
    pthread_mutex_lock(&mutex_cores);
    socket_buscado = socket_datos;
    t_core_informacion *encontrado = list_find(cores_conectados, coincide_el_socket_buscado);
    pthread_mutex_unlock(&mutex_cores);
    return encontrado;
}

static bool el_core_esta_libre(void *elemento) {
    t_core_informacion *core = elemento;
    return core->job_en_ejecucion == NULL && core->socket_datos != -1; //lucas(2/9): lo mismo, -1 para descartar los caidos
}

t_core_informacion *algun_core_libre(void) {
    pthread_mutex_lock(&mutex_cores);
    t_core_informacion *libre = list_find(cores_conectados, el_core_esta_libre);
    pthread_mutex_unlock(&mutex_cores);
    return libre;
}

void liberar_core(t_core_informacion *core) {
    core->job_en_ejecucion = NULL; //lucas(2/9): si, el NULL para indicar que esta libre
    sem_post(&sem_replanificar);
}

//~~~~~~~~~ para el grado de multiprogramacion est parte~~~~~~~~~~~~~~~~~+
static bool el_core_esta_ejecutando(void *elemento) { //aux
    return ((t_core_informacion *)elemento)->job_en_ejecucion != NULL; //lucas(2/9): va a devolver TRUE si ese core tiene
                                                                    //un job asignado, no me importa el id, ni el socker, solo si esta ocupado o libre
}
//lucas(2/9): enfocado para planificacion d largo plazo
uint32_t contar_jobs_en_sistema(void) {
    uint32_t total = cantidad_en_ready() + cantidad_en_block();

    pthread_mutex_lock(&mutex_cores);
    //lucas(2/9): de la commons, recorre TODOS los elementos de la lista y cuenta 
    //cuantos hacen que el predicado devuelva TRUE
    total += list_count_satisfying(cores_conectados, el_core_esta_ejecutando);
    pthread_mutex_unlock(&mutex_cores);
    return total;
}