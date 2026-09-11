/**
 * @file debounce.h
 * @brief Debounce logiciel simple par comptage de temps stable (pure logique,
 *        indépendant du HAL -> testable sur host).
 */
#ifndef DEBOUNCE_H
#define DEBOUNCE_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DEBOUNCE_STABLE_MS  20u  /* durée pendant laquelle l'état doit être stable */

typedef struct
{
    bool     last_raw_state;
    bool     stable_state;
    uint32_t last_change_ms;
} debounce_t;

void debounce_init(debounce_t *db, bool initial_state);

/**
 * @brief À appeler à chaque échantillon (ex: interruption EXTI ou polling).
 * @param db        Contexte de debounce.
 * @param raw_state État brut lu sur la broche.
 * @param now_ms    Horodatage courant en millisecondes.
 * @return true si l'état stable vient de changer (front détecté).
 */
bool debounce_update(debounce_t *db, bool raw_state, uint32_t now_ms);

#ifdef __cplusplus
}
#endif

#endif /* DEBOUNCE_H */
