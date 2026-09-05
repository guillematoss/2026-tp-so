#ifndef PLACA_MEMORIA_INSTRUCCIONES_H_
#define PLACA_MEMORIA_INSTRUCCIONES_H_

#include "placa_base.h"

void instrucciones_inicializar(void); //antes de aceptar conexiones
resultado_operacion instrucciones_crear_job(uint32_t jid, const char *archivo); //se llama cuando llega crear_job
/* Devuelve una COPIA de la instrucción correspondiente al PC 
(el llamador es dueño del puntero devuelto y debe hacer free() cuando termine de usarlo), 
o NULL si el Job no existe o el PC está fuera de rango. */ 
char *instrucciones_obtener(uint32_t jid, uint32_t pc);
void instrucciones_eliminar_job(uint32_t jid); //cuando el job termina, libera todas las líneas guardadas del job
void instrucciones_destruir(void); //"limpieza"

#endif