#include <esp_heap_caps.h>
#include "ReseauBorne.h"

// Refuse une nouvelle session TLS quand le tas interne ne peut plus l'accueillir : la
// négociation échouerait de toute façon après avoir consommé la mémoire du serveur web.
bool MemoireSuffisantePourTLS(const char *usage) {
  const uint32_t capacites = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
  const uint32_t libre = heap_caps_get_free_size(capacites);
  const uint32_t bloc = heap_caps_get_largest_free_block(capacites);
  if (MemoirePermetTLS(libre, bloc)) return true;
  DIAGNOSTIC_ERREUR(MemoireTLS);
  static unsigned long dernierMessage = 0;
  static bool signale = false;
  if (!signale || millis() - dernierMessage >= 300000UL) {
    signale = true;
    dernierMessage = millis();
    Serial.printf("%s : connexion TLS reportée, mémoire insuffisante (libre %lu, bloc %lu octets)\n",
                  usage, static_cast<unsigned long>(libre), static_cast<unsigned long>(bloc));
  }
  return false;
}
