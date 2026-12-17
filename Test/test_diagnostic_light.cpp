#define ROUTEUR_BUILD_LIGHT
#define ROUTEUR_DIAGNOSTIC_WEB
#include "../DiagnosticLight.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <string>

static uint32_t horlogeUs = 0;
static uint32_t horlogeMillis = 0;
static bool sectionCritique = false;
uint32_t micros() { return horlogeUs; }
uint32_t millis() { return horlogeMillis; }
typedef int portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED 0
void portENTER_CRITICAL(portMUX_TYPE *) {
  assert(!sectionCritique);
  sectionCritique = true;
}
void portEXIT_CRITICAL(portMUX_TYPE *) {
  assert(sectionCritique);
  sectionCritique = false;
}
unsigned int uxTaskGetNumberOfTasks() { return 10; }
unsigned int uxTaskGetStackHighWaterMark(void *) { return 4000; }
struct {
  int RSSI() { assert(!sectionCritique); return -60; }
  int status() { return 3; }
} WiFi;
struct {
  void printf(const char *, ...) { assert(!sectionCritique); }
  void println(const char *) { assert(!sectionCritique); }
} Serial;
struct ServeurTest {
  int code = 0;
  std::string corps;
  bool sansCache = false;
  void send(int statut, const char *, const char *texte) {
    assert(!sectionCritique);
    code = statut;
    corps = texte;
  }
  void send_P(int statut, const char *, const char *texte, size_t taille) {
    assert(!sectionCritique);
    code = statut;
    corps.assign(texte, taille);
  }
  void sendHeader(const char *nom, const char *valeur) {
    sansCache = std::string(nom) == "Cache-Control" && std::string(valeur) == "no-store";
  }
} server;
std::string CleAcces, CleAccesRef;
void ExtraitCookie() {}
static const char *Version = "17.test";
unsigned int MQTTRepet = 0, subMQTT = 0, ModeReseau = 0, TempoRTEon = 0;
unsigned int PureControlPeriodeMinutes = 1, PureControlPelletPeriodeMinutes = 30;
uint32_t ZendureBatteryIP = 0;
int Nbr_DS18B20 = 0, NbActions = 0;
std::string Source_Temp[4];
#define LES_ROUTEURS_MAX 8
uint32_t RMS_IP[LES_ROUTEURS_MAX] = {};
struct ActionTest {
  int Actif;
  std::string Host;
};
ActionTest LesActions[10] = {};
unsigned int MQTTTLS = 1;
struct {
  bool connected() { return true; }
} clientMQTT;
volatile bool tachePureControlActive = false, tachePelletsPureControlActive = true;

#include "../DiagnosticLight.ino"

void RetourAnticipe() {
  DIAGNOSTIC_CHRONO(Connexion3CT);
  horlogeUs += 150000;
  horlogeMillis += 150;
  return;
}

int main() {
  MesureDiagnostic mesure;
  mesure.Ajouter(500, 10);
  mesure.Ajouter(250000, 20);
  mesure.Ajouter(1000, 30);
  assert(mesure.appels == 3);
  assert(mesure.derniereUs == 1000);
  assert(mesure.maximumUs == 250000);
  assert(mesure.picMillis == 20);
  assert(mesure.depassements == 1);
  assert(mesure.dernierLentMillis == 20);

  mesure.Ajouter(100000, 40);
  assert(mesure.depassements == 1);
  mesure.Ajouter(100001, 50);
  assert(mesure.depassements == 2);
  assert(mesure.dernierLentMillis == 50);
  assert(mesure.picMillis == 20);
  mesure.Ajouter(300000, 60);
  assert(mesure.maximumUs == 300000);
  assert(mesure.picMillis == 60);
  assert(mesure.depassements == 3);

  RetourAnticipe();
  const MesureDiagnostic &connexion = mesuresDiagnostic[static_cast<size_t>(EtapeDiagnostic::Connexion3CT)];
  assert(connexion.appels == 1 && connexion.maximumUs == 150000 && connexion.depassements == 1);
  horlogeUs = UINT32_MAX - 50;
  {
    DIAGNOSTIC_CHRONO(Lecture3CT);
    horlogeUs += 101;
  }
  assert(mesuresDiagnostic[static_cast<size_t>(EtapeDiagnostic::Lecture3CT)].derniereUs == 101);

  char tampon[8] = {};
  size_t taille = 0;
  assert(DiagnosticAjouter(tampon, sizeof(tampon), taille, "%s", "123"));
  assert(!DiagnosticAjouter(tampon, sizeof(tampon), taille, "%s", "45678"));
  assert(taille == 3);

  CleAccesRef = "cle";
  handleDiagnostic();
  assert(server.code == 403);
  CleAcces = CleAccesRef;
  handleDiagnostic();
  assert(server.code == 200 && server.sansCache);
  assert(server.corps.find("\"tempo_option\":false") != std::string::npos);
  assert(server.corps.find("\"tempo_reseau\":false") != std::string::npos);

  assert(server.corps.find("\"mqtt_tls\":true,\"mqtt_connecte\":true,\"purecontrol_actif\":false,\"pellets_actif\":true") != std::string::npos);

  // Minima de fenêtre : le pic bref de la fenêtre précédente est publié puis oublié.
  horlogeMillis = 30000;
  JournalDiagnostic();
  heapTestLibre = 20000;
  heapTestBloc = 9000;
  horlogeMillis += 200;
  JournalDiagnostic();
  heapTestLibre = 80000;
  heapTestBloc = 60000;
  horlogeMillis = 60000;
  JournalDiagnostic();
  assert(heapMin30s == 20000 && blocMin30s == 9000);
  horlogeMillis = 90000;
  JournalDiagnostic();
  assert(heapMin30s == 80000 && blocMin30s == 60000);
  handleDiagnostic();
  assert(server.corps.find("\"heap_min_30s\":80000,\"bloc_min_30s\":60000") != std::string::npos);

  TempoRTEon = 1;
  ModeReseau = 1;
  for (size_t i = 0; i < NB_ETAPES_DIAGNOSTIC; i++) {
    MesureDiagnostic &m = mesuresDiagnostic[i];
    m.appels = m.derniereUs = m.maximumUs = m.depassements = m.picMillis = m.dernierLentMillis = UINT32_MAX;
  }
  for (size_t i = 0; i < NB_ERREURS_DIAGNOSTIC; i++) erreursDiagnostic[i] = UINT32_MAX;
  DiagnosticOctets(false, UINT32_MAX);
  DiagnosticOctets(true, UINT32_MAX);
  handleDiagnostic();
  assert(server.code == 200 && server.corps.size() < 4096);
  assert(server.corps.find("\"tempo_option\":true") != std::string::npos);
  assert(server.corps.find("\"tempo_reseau\":false") != std::string::npos);
  puts(server.corps.c_str());
  puts("Diagnostic light : pics, retours anticipes, debordement horloge, acces et tampon borne OK.");
}
