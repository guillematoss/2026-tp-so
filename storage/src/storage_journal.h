#ifndef STORAGE_JOURNAL_H_
#define STORAGE_JOURNAL_H_

#include "storage_base.h"

#define TAM_NOMBRE_CHECKPOINT 23

typedef enum {
    MOD_DIR,
    MOD_FAT,
    MOD_WRITE
} t_tipo_modificacion;

typedef struct {
    t_tipo_modificacion tipo;
    uint32_t indice_dir;//MOD_DIR
    uint8_t estado_dir;//MOD_DIR
    char nombre_checkpoint[TAM_NOMBRE_CHECKPOINT];//MOD_DIR
    uint32_t tam_checkpoint;//MOD_DIR
    uint32_t bloque_inicial;//MOD_DIR
    uint32_t entrada_fat;//MOD_FAT
    uint32_t valor_fat;//MOD_FAT
    uint32_t nro_bloque;//MOD_WRITE
    uint8_t *contenido_bloque;//MOD_WRITE
} t_modificacion_journal;

typedef struct {
    uint32_t id;
    char nombre_checkpoint[TAM_NOMBRE_CHECKPOINT];
    bool tiene_commit;
    bool tiene_applied;
    t_list *modificaciones;
} t_asiento_journal;

bool abrir_archivo_journal(void);
t_list *leer_asientos_journal(void);

int valor_hexadecimal(char caracter);

t_asiento_journal *crear_asiento_journal(char *nombre_checkpoint);
void destruir_asiento_journal(void *elemento);

void agregar_mod_dir(t_asiento_journal *asiento, uint32_t indice, uint8_t estado, char *nombre, uint32_t tam, uint32_t bloque_ini);
void agregar_mod_fat(t_asiento_journal *asiento, uint32_t entrada, uint32_t valor);
void agregar_mod_write(t_asiento_journal *asiento, uint32_t bloque, void *contenido);

bool registrar_y_commitear_asiento(t_asiento_journal *asiento);
bool marcar_asiento_applied(t_asiento_journal *asiento);

#endif