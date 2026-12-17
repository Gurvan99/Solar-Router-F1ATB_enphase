#ifdef ROUTEUR_DIAGNOSTIC_WEB
#include <esp_heap_caps.h>
#include <esp_arduino_version.h>
#include <stdarg.h>

static const size_t NB_ETAPES_DIAGNOSTIC = static_cast<size_t>(EtapeDiagnostic::Nombre);
static const size_t NB_ERREURS_DIAGNOSTIC = static_cast<size_t>(ErreurDiagnostic::Nombre);
static MesureDiagnostic mesuresDiagnostic[NB_ETAPES_DIAGNOSTIC];
static uint32_t erreursDiagnostic[NB_ERREURS_DIAGNOSTIC] = {};
static uint32_t octetsDiagnostic[2][2] = {};  // dernier et maximum : 3CT, batterie
static portMUX_TYPE verrouDiagnostic = portMUX_INITIALIZER_UNLOCKED;
static const char *const nomsEtapesDiagnostic[] = {
  "boucle", "web", "html", "ajax_data", "ajax_actions", "ajax_rapide", "historique",
  "zendure", "connexion_3ct", "attente_3ct", "lecture_3ct", "analyse_3ct",
  "connexion_batterie", "attente_batterie", "lecture_batterie", "analyse_batterie",
  "mqtt", "tempo", "temperature", "routeurs", "commande_http", "purecontrol", "pellets",
  "journal", "reseau"
};
static const char *const nomsErreursDiagnostic[] = {
  "reessai_3ct", "connexion_3ct", "timeout_3ct", "reponse_3ct",
  "connexion_batterie", "timeout_batterie", "reponse_batterie", "niveau_batterie", "wifi_deconnexion",
  "memoire_tls"
};
static_assert(sizeof(nomsEtapesDiagnostic) / sizeof(nomsEtapesDiagnostic[0]) == NB_ETAPES_DIAGNOSTIC, "Etapes diagnostic");
static_assert(sizeof(nomsErreursDiagnostic) / sizeof(nomsErreursDiagnostic[0]) == NB_ERREURS_DIAGNOSTIC, "Erreurs diagnostic");

ChronometreDiagnostic::ChronometreDiagnostic(EtapeDiagnostic etape)
    : etape_(etape), debutUs_(micros()) {}

ChronometreDiagnostic::~ChronometreDiagnostic() {
  const uint32_t duree = static_cast<uint32_t>(micros()) - debutUs_;
  const uint32_t maintenant = millis();
  portENTER_CRITICAL(&verrouDiagnostic);
  mesuresDiagnostic[static_cast<size_t>(etape_)].Ajouter(duree, maintenant);
  portEXIT_CRITICAL(&verrouDiagnostic);
}

void DiagnosticCompter(ErreurDiagnostic erreur) {
  portENTER_CRITICAL(&verrouDiagnostic);
  erreursDiagnostic[static_cast<size_t>(erreur)]++;
  portEXIT_CRITICAL(&verrouDiagnostic);
}

void DiagnosticOctets(bool batterie, uint32_t octets) {
  const size_t index = batterie ? 1 : 0;
  portENTER_CRITICAL(&verrouDiagnostic);
  octetsDiagnostic[index][0] = octets;
  if (octets > octetsDiagnostic[index][1]) octetsDiagnostic[index][1] = octets;
  portEXIT_CRITICAL(&verrouDiagnostic);
}

// Minima mémoire de la fenêtre de 30 s en cours et de la dernière fenêtre terminée :
// distinguent une baisse durable (fuite/fragmentation) d'un pic ponctuel, que heap_min
// (minimum depuis le démarrage) ne permet pas de dater. Accédés seulement depuis loop().
static uint32_t heapMinFenetre = UINT32_MAX, blocMinFenetre = UINT32_MAX;
static uint32_t heapMin30s = 0, blocMin30s = 0;
// Définies dans EnvoiPureControl.ino, concaténé après ce fichier.
extern volatile bool tachePureControlActive;
extern volatile bool tachePelletsPureControlActive;

void EchantillonnerMemoireDiagnostic(uint32_t maintenant) {
  static uint32_t dernierEchantillon = 0;
  if (maintenant - dernierEchantillon < 200) return;
  dernierEchantillon = maintenant;
  const uint32_t capacites = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
  const uint32_t libre = heap_caps_get_free_size(capacites);
  const uint32_t bloc = heap_caps_get_largest_free_block(capacites);
  if (libre < heapMinFenetre) heapMinFenetre = libre;
  if (bloc < blocMinFenetre) blocMinFenetre = bloc;
}

void JournalDiagnostic() {
  static uint32_t dernierJournal = 0;
  const uint32_t maintenant = millis();
  EchantillonnerMemoireDiagnostic(maintenant);
  if (maintenant - dernierJournal < 30000) return;
  dernierJournal = maintenant;
  heapMin30s = heapMinFenetre;
  blocMin30s = blocMinFenetre;
  heapMinFenetre = blocMinFenetre = UINT32_MAX;
  DIAGNOSTIC_CHRONO(Journal);
  MesureDiagnostic boucle, web, zendure;
  uint32_t erreurs[NB_ERREURS_DIAGNOSTIC];
  portENTER_CRITICAL(&verrouDiagnostic);
  boucle = mesuresDiagnostic[static_cast<size_t>(EtapeDiagnostic::Boucle)];
  web = mesuresDiagnostic[static_cast<size_t>(EtapeDiagnostic::Web)];
  zendure = mesuresDiagnostic[static_cast<size_t>(EtapeDiagnostic::Zendure)];
  memcpy(erreurs, erreursDiagnostic, sizeof(erreurs));
  portEXIT_CRITICAL(&verrouDiagnostic);
  const uint32_t capacites = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
  Serial.printf("[Diagnostic light] ms=%lu heap=%u min=%u bloc=%u min30s=%lu/%lu RSSI=%d wifi=%d taches=%u\n",
                static_cast<unsigned long>(maintenant),
                heap_caps_get_free_size(capacites), heap_caps_get_minimum_free_size(capacites),
                heap_caps_get_largest_free_block(capacites), static_cast<unsigned long>(heapMin30s),
                static_cast<unsigned long>(blocMin30s), WiFi.RSSI(),
                static_cast<int>(WiFi.status()), uxTaskGetNumberOfTasks());
  Serial.printf("[Diagnostic light] max_us boucle=%lu web=%lu zendure=%lu pics_ms=%lu/%lu/%lu lents=%lu/%lu/%lu\n",
                static_cast<unsigned long>(boucle.maximumUs), static_cast<unsigned long>(web.maximumUs),
                static_cast<unsigned long>(zendure.maximumUs), static_cast<unsigned long>(boucle.picMillis),
                static_cast<unsigned long>(web.picMillis), static_cast<unsigned long>(zendure.picMillis),
                static_cast<unsigned long>(boucle.depassements), static_cast<unsigned long>(web.depassements),
                static_cast<unsigned long>(zendure.depassements));
  Serial.printf("[Diagnostic light] erreurs 3ct=%lu/%lu/%lu/%lu batterie=%lu/%lu/%lu/%lu wifi=%lu tls_memoire=%lu\n",
                static_cast<unsigned long>(erreurs[0]), static_cast<unsigned long>(erreurs[1]),
                static_cast<unsigned long>(erreurs[2]), static_cast<unsigned long>(erreurs[3]),
                static_cast<unsigned long>(erreurs[4]), static_cast<unsigned long>(erreurs[5]),
                static_cast<unsigned long>(erreurs[6]), static_cast<unsigned long>(erreurs[7]),
                static_cast<unsigned long>(erreurs[8]), static_cast<unsigned long>(erreurs[9]));
}

bool DiagnosticAjouter(char *tampon, size_t capacite, size_t &taille, const char *format, ...) {
  va_list arguments;
  va_start(arguments, format);
  const int ecrits = vsnprintf(tampon + taille, capacite - taille, format, arguments);
  va_end(arguments);
  if (ecrits < 0 || static_cast<size_t>(ecrits) >= capacite - taille) return false;
  taille += static_cast<size_t>(ecrits);
  return true;
}

void handleDiagnostic() {
  ExtraitCookie();
  if (CleAccesRef != CleAcces) {
    server.send(403, "text/plain", "Acces refuse.");
    return;
  }
  MesureDiagnostic mesures[NB_ETAPES_DIAGNOSTIC];
  uint32_t erreurs[NB_ERREURS_DIAGNOSTIC], octets[2][2];
  portENTER_CRITICAL(&verrouDiagnostic);
  memcpy(mesures, mesuresDiagnostic, sizeof(mesures));
  memcpy(erreurs, erreursDiagnostic, sizeof(erreurs));
  memcpy(octets, octetsDiagnostic, sizeof(octets));
  portEXIT_CRITICAL(&verrouDiagnostic);

  bool mqtt = MQTTRepet > 0 || subMQTT == 1;
  bool routeurs = false, commandesHTTP = false;
  for (int i = 0; i < 4; i++) mqtt = mqtt || Source_Temp[i] == "tempMqtt";
  for (int i = 1; i < LES_ROUTEURS_MAX; i++) routeurs = routeurs || RMS_IP[i] > 0;
  for (int i = 1; i < NbActions; i++) {
    commandesHTTP = commandesHTTP || (LesActions[i].Actif > 0 && LesActions[i].Host.length() > 0);
  }

  // Le serveur est synchrone : un tampon fixe evite une allocation et un gros tableau sur sa pile.
  static char reponse[4096];
  size_t taille = 0;
  const uint32_t capacites = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
  bool complet = DiagnosticAjouter(reponse, sizeof(reponse), taille,
      "{\"ms\":%lu,\"firmware\":\"%s\",\"compilation\":\"%s %s\",\"core\":\"%s\","
      "\"heap\":%u,\"heap_min\":%u,\"bloc_max\":%u,\"heap_min_30s\":%lu,\"bloc_min_30s\":%lu,"
      "\"rssi\":%d,\"wifi\":%d,\"taches\":%u,"
      "\"pile_libre\":%u,\"services\":{\"mode_reseau\":%u,\"batterie\":%s,\"mqtt\":%s,"
      "\"mqtt_tls\":%s,\"mqtt_connecte\":%s,\"purecontrol_actif\":%s,\"pellets_actif\":%s,"
      "\"tempo_option\":%s,\"tempo_reseau\":%s,\"routeurs\":%s,\"commandes_http\":%s,"
      "\"ds18b20\":%d,\"purecontrol_minutes\":%u,\"pellets_minutes\":%u},"
      "\"colonnes\":[\"appels\",\"dernier_us\",\"max_us\",\"lents_100ms\",\"pic_ms\",\"dernier_lent_ms\"],\"etapes\":{",
      static_cast<unsigned long>(millis()), Version, __DATE__, __TIME__, ESP_ARDUINO_VERSION_STR,
      heap_caps_get_free_size(capacites), heap_caps_get_minimum_free_size(capacites),
      heap_caps_get_largest_free_block(capacites), static_cast<unsigned long>(heapMin30s),
      static_cast<unsigned long>(blocMin30s), WiFi.RSSI(), static_cast<int>(WiFi.status()),
      uxTaskGetNumberOfTasks(), uxTaskGetStackHighWaterMark(nullptr), ModeReseau,
      ZendureBatteryIP > 0 ? "true" : "false", mqtt && ModeReseau < 2 ? "true" : "false",
      MQTTTLS == 1 ? "true" : "false", clientMQTT.connected() ? "true" : "false",
      tachePureControlActive ? "true" : "false", tachePelletsPureControlActive ? "true" : "false",
      TempoRTEon == 1 ? "true" : "false", TempoRTEon == 1 && ModeReseau == 0 ? "true" : "false",
      routeurs ? "true" : "false", commandesHTTP ? "true" : "false", Nbr_DS18B20,
      PureControlPeriodeMinutes, PureControlPelletPeriodeMinutes);
  for (size_t i = 0; complet && i < NB_ETAPES_DIAGNOSTIC; i++) {
    const MesureDiagnostic &m = mesures[i];
    complet = DiagnosticAjouter(reponse, sizeof(reponse), taille, "%s\"%s\":[%lu,%lu,%lu,%lu,%lu,%lu]",
        i == 0 ? "" : ",", nomsEtapesDiagnostic[i], static_cast<unsigned long>(m.appels),
        static_cast<unsigned long>(m.derniereUs), static_cast<unsigned long>(m.maximumUs),
        static_cast<unsigned long>(m.depassements), static_cast<unsigned long>(m.picMillis),
        static_cast<unsigned long>(m.dernierLentMillis));
  }
  if (complet) complet = DiagnosticAjouter(reponse, sizeof(reponse), taille, "},\"erreurs\":{");
  for (size_t i = 0; complet && i < NB_ERREURS_DIAGNOSTIC; i++) {
    complet = DiagnosticAjouter(reponse, sizeof(reponse), taille, "%s\"%s\":%lu",
        i == 0 ? "" : ",", nomsErreursDiagnostic[i], static_cast<unsigned long>(erreurs[i]));
  }
  if (complet) complet = DiagnosticAjouter(reponse, sizeof(reponse), taille,
      "},\"octets_3ct\":[%lu,%lu],\"octets_batterie\":[%lu,%lu]}",
      static_cast<unsigned long>(octets[0][0]), static_cast<unsigned long>(octets[0][1]),
      static_cast<unsigned long>(octets[1][0]), static_cast<unsigned long>(octets[1][1]));
  if (!complet) {
    Serial.println("Diagnostic light : tampon de reponse insuffisant.");
    server.send(500, "text/plain", "Diagnostic trop volumineux.");
    return;
  }
  server.sendHeader("Cache-Control", "no-store");
  server.send_P(200, "application/json", reponse, taille);
}
#endif
