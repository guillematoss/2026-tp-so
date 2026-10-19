#ifndef __CONEXION_H__
#define __CONEXION_H__
#define CLIENTE_DESCONECTADO ((op_code)-1)

#include "serializacion.h"
#include <unistd.h>
#include <sys/socket.h>
#include <netdb.h>
#include <arpa/inet.h>

typedef enum{
    HANDSHAKE_PLANIFICADOR,
    HANDSHAKE_CORE,
    HANDSHAKE_OK,
    PAQUETE,
    CREAR_JOB, //lucas(3/9): plani --> placa, en plani_conexion hago el envio
    RESPUESTA_CREAR_JOB, //lucas(4/9): placa --> plani
    ENVIAR_JOB, //lucas(4/9): planificador --> core
    FINALIZAR_JOB, //lucas(4/9): planificador --> placa
    DEVOLVER_JOB, //lucas(4/9): core --> planificador
    INTERRUPCION, //lucas(4/9): planificador --> Core por el socket de interrupcion
    HANDSHAKE_CORE_INTERRUPCIONES, //lucas(5/9): core --> plani, SEGUNDO socket
    SYSCALL_INIT_JOB, //lucas(5/9): core --> plani
    RESPUESTA_INIT_JOB, //lucas(5/9): plani --> core
    OBTENER_INSTRUCCION, //Coore --> placa 
    ENVIAR_INSTRUCCION,  //Placa --> core
    ASIGNAR_ESPACIO, //lucas(9/9): Plani --> placa
    RESPUESTA_ASIGNAR_ESPACIO, //lucas(9/9): placa --> plani
    LIBERAR_ESPACIO, //lucas(9/9): plani --> placa
    RESPUESTA_LIBERAR_ESPACIO, //lucas(9/9): placa --> plani
    SYSCALL_ALLOC, //lucas(9/9): core --> plani
    RESPUESTA_ALLOC, //lucas(9/9): plani --> core
    SYSCALL_FREE, //lucas(9/9): core --> plani
    RESPUESTA_FREE, //lucas(9/9): plani --> core
    CARGAR_PAGINA, //lucas(9/9): plani --> placa
    RESPUESTA_CARGAR_PAGINA, //lucas(9/9): placa --> plani
    OBTENER_MARCO, //melanie(11/9): core --> placa
    RESPUESTA_OBTENER_MARCO, //melanie(11/9): placa --> core
    INFORMAR_TAM, //melanie(16/9): placa --> core
    LEER_MEMORIA,
    RESPUESTA_LEER_MEMORIA,
    SYSCALL_LOAD_BATCH, // core --> plani
    SYSCALL_LABEL, // core --> plani
    SYSCALL_REPORT, // core --> plani
    DESLOCKEAR_PAGINAS, //LUCAS(12/10): core --> placa  // plani --> placa
    ESCRIBIR_MEMORIA, // plani / core --> placa
    RESPUESTA_ESCRIBIR_MEMORIA, // placa --> plani / core
    SYSCALL_SAVE_CHECKPOINT, //lucas(14/10): core --> plani
    SYSCALL_LOAD_CHECKPOINT, //lucas(17/10): core --> plani
    SYSCALL_DELETE_CHECKPOINT, //lucas(17/10): core --> plani
    GUARDAR_CHECKPOINT, //lucas(18/10): plani --> storage
    RESPUESTA_GUARDAR_CHECKPOINT, //lucas(17/10): storage --> plani
    CARGAR_CHECKPOINT, //lucas(17/10): plani --> storage
    RESPUESTA_CARGAR_CHECKPOINT, //lucas(17/10): storage --> plani
    ELIMINAR_CHECKPOINT, //lucas(17/10): plani --> storage
    RESPUESTA_ELIMINAR_CHECKPOINT, //lucas(17/10): storafge --> plani
} op_code;

//lucas(3/9): motivo por el que el core devuelve el job al planidicador
typedef enum {
    MOTIVO_EXIT,
    MOTIVO_FIN_QUANTUM,
    MOTIVO_PAGE_FAULT,
    MOTIVO_SYSCALL_BLOQUEANTE,
} motivo_devolucion;


typedef enum {
    MARCO_OK,
    MARCO_PAGE_FAULT,
} resultado_marco;

//lucas(3/9): mas en general para las operaciones que pueden fallar o no
typedef enum {
    RESULTADO_OK,
    RESULTADO_SIN_ESPACIO,
    RESULTADO_NO_EXISTE,
    RESULTADO_ERROR,
} resultado_operacion;

typedef struct {
    op_code codigo_operacion;
    Buffer payload;
} Paquete; //lo que va a viajar entre modulos basicamente 

// ~~~~~~~~~~~~~~~~+ SERVIDOR ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
int iniciar_servidor(const char *puerto); //levanta el servidor pero si falla, chau, se corta el programa
int intentar_iniciar_servidor(const char *puerto); //lo mismo pero devuelve -1 en vez de cortar en si 
int esperar_cliente(int socket_servidor);

//~~~~~~~~~~~~~~~~~~ CLIENTE ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
int crear_conexion(const char *ip, const char *puerto); //va a devolver -1 si falla, y el que llama es el que va a decidir que hacer
void liberar_conexion(int socket_descriptor);
//lee IP_<MODULO> y PUERTO_<MODULO> del config, conecta, manda el handshake y espera el HANDSHAKE_OK
//si algo falla, devuelve el socket o -1
int conectar_modulo(op_code tipo_handshake, t_config *config, const char *nombre_modulo); 
//Igual, pero podes mandar un payload en el handshake (ej: el Core manda su id ponele)
int conectar_modulo_con_paquete(const Paquete *handshake, t_config *config, const char *nombre_modulo);

//~~~~~~~~~~~~~~~~~~~~~~~~PAQUETES ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
void crear_paquete(Paquete *paquete, op_code codigo_operacion);
void liberar_paquete(Paquete *paquete);

// wrappers de send/recv que insisten hasta mover TODOS los bytes pedidos
bool enviar_bytes(int socket, const void *bytes, ssize_t cantidad);
bool recibir_bytes(int socket, void *bytes, ssize_t cantidad);

bool enviar_buffer(int socket, const Buffer *buffer);
bool recibir_buffer(int socket, Buffer *buffer);

bool enviar_paquete(int socket, const Paquete *paquete);
bool recibir_paquete(int socket, Paquete *paquete);

// manda un op_code solo, con payload vacio (pensado para el HANDSHAKE_OK)
void enviar_codigo(int socket, op_code codigo_operacion);
op_code recibir_codigo(int socket);

//espera hasta recibir un paquete con ese op_code, descartando los demas
bool esperar_paquete(Paquete *resultado, op_code operacion_esperada, int socket);

#endif
