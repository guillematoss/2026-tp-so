#ifndef PLANI_QUANTUM_H_
#define PLANI_QUANTUM_H_

#include "plani_core.h"

//lucas(2/9): si el algoritmo es RR, va arrancar un temporizador para esa rafaga
//claro con cualquier otro algoritmo no hace nada
void arrancar_quantum_si_corresponde(uint32_t id_core, uint32_t jid, uint32_t numero_de_despacho);
#endif