#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <math.h>
#include <time.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

const char *PURECONTROL_URL = "https://connect.purecontrol.com/api/v1/time-series";
const uint32_t PURECONTROL_TAILLE_PILE = 8000;

struct DonneesPureControl {
  String token;
  String identifiants[4];
  float temperatures[4];
  bool aEnvoyer[4] = { false, false, false, false };
  time_t horodatage = 0;
};

struct DonneesPelletsPureControl {
  String token;
  String ip;
  String identifiant;
  unsigned int periodeMinutes = 0;
  time_t horodatage = 0;
};

DonneesPureControl donneesPureControl;
DonneesPelletsPureControl donneesPelletsPureControl;
volatile bool tachePureControlActive = false;
volatile bool tachePelletsPureControlActive = false;
unsigned long dernierEnvoiPureControlMillis = 0;
unsigned long dernierEnvoiPelletsPureControlMillis = 0;
bool envoiPelletsPureControlPlanifie = false;
double dernierTotalPellets = 0;
bool referenceTotalPelletsInitialisee = false;
time_t heureDernierTotalPellets = 0;
String derniereIPPellets;
String dernierIdentifiantPellets;
unsigned int dernierePeriodePellets = 0;

bool IdentifiantPureControlValide(const String &identifiant) {
  if (identifiant.length() == 0 || identifiant.length() > 10) return false;
  bool nonNul = false;
  for (size_t i = 0; i < identifiant.length(); i++) {
    if (identifiant[i] < '0' || identifiant[i] > '9') return false;
    if (identifiant[i] != '0') nonNul = true;
  }
  return nonNul;
}

bool TokenPureControlValide(const String &token) {
  if (token.length() != 32) return false;
  for (size_t i = 0; i < token.length(); i++) {
    if (token[i] < 0x21 || token[i] > 0x7e) return false;
  }
  return true;
}
template<typename T>
bool EnvoyerMesuresPureControl(const String &token, time_t horodatage,
                               const String identifiants[], const T valeurs[],
                               size_t nombreValeurs) {
  if (nombreValeurs == 0) return false;

  JsonDocument document;
  JsonObject valeursJSON = document["values"].to<JsonObject>();
  valeursJSON["time"].to<JsonArray>().add(static_cast<unsigned long>(horodatage));
  for (size_t i = 0; i < nombreValeurs; i++) {
    valeursJSON[identifiants[i]].to<JsonArray>().add(valeurs[i]);
  }
  String corps;
  serializeJson(document, corps);

  NetworkClientSecure client;
  client.setInsecure();
  HTTPClient requete;
  requete.setConnectTimeout(5000);
  requete.setTimeout(5000);
  bool succes = false;
  if (!requete.begin(client, PURECONTROL_URL)) {
    Serial.println("PureControl : initialisation HTTPS impossible");
  } else {
    requete.addHeader("Authorization", String("Bearer ") + token);
    requete.addHeader("Content-Type", "application/json");
    requete.addHeader("Connection", "close");
    const int codeHTTP = requete.POST(corps);
    String detailReponse;
    if (codeHTTP >= 0) {
      detailReponse = requete.getString();
      detailReponse.replace('\r', ' ');
      detailReponse.replace('\n', ' ');
      if (detailReponse.length() > 120) detailReponse.remove(120);
    }
    if (codeHTTP == 200 || codeHTTP == 201) {
      Serial.println("Mesures PureControl envoyées.");
      succes = true;
    } else {
      const String erreur = codeHTTP < 0 ? requete.errorToString(codeHTTP) : "HTTP " + String(codeHTTP);
      char detailTLS[128] = {};
      client.lastError(detailTLS, sizeof(detailTLS));
      Serial.println("Echec envoi PureControl : " + erreur +
                     (detailTLS[0] != '\0' ? " (TLS/réseau : " + String(detailTLS) + ")" : "") +
                     (detailReponse.length() > 0 ? " — " + detailReponse : ""));
    }
    requete.end();
  }
  client.stop();
  return succes;
}

void TacheEnvoiPureControl(void *) {
  String identifiants[4];
  float valeurs[4];
  size_t nombreValeurs = 0;
  for (int i = 0; i < 4; i++) {
    if (donneesPureControl.aEnvoyer[i]) {
      identifiants[nombreValeurs] = donneesPureControl.identifiants[i];
      valeurs[nombreValeurs] = donneesPureControl.temperatures[i];
      nombreValeurs++;
    }
  }
  EnvoyerMesuresPureControl(donneesPureControl.token, donneesPureControl.horodatage,
                            identifiants, valeurs, nombreValeurs);
  tachePureControlActive = false;
  vTaskDelete(nullptr);
}

void GestionTemperaturesPureControl(unsigned long maintenant) {
  if (PureControlPeriodeMinutes == 0) {
    return;
  }
  if (!TokenPureControlValide(PureControlApiToken)) {
    return;
  }
  if (ModeReseau != 0) {
    return;
  }
  if (!HeureValide) {
    return;
  }
  if (tachePureControlActive) {
    return;
  }

  const unsigned long periodeMillis = static_cast<unsigned long>(PureControlPeriodeMinutes) * 60000UL;
  if (maintenant - dernierEnvoiPureControlMillis < periodeMillis) {
    return;
  }

  const time_t horodatage = time(nullptr);
  if (horodatage < 1600000000) {
    return;
  }

  donneesPureControl.token = PureControlApiToken;
  donneesPureControl.horodatage = horodatage;
  uint8_t nombreValeurs = 0;
  for (int i = 0; i < 4; i++) {
    donneesPureControl.aEnvoyer[i] = false;
    const int canal = PureControlCanal[i];
    const String &identifiant = PureControlId[i];
    if (canal < 0 || canal >= 4) {
      continue;
    }
    if (!IdentifiantPureControlValide(identifiant)) {
      continue;
    }
    if (Source_Temp[canal] == "tempNo" || TemperatureValide[canal] <= 0 ||
        !isfinite(temperature[canal]) || temperature[canal] < -50 || temperature[canal] > 150) {
      continue;
    }

    bool identifiantDejaUtilise = false;
    for (int precedent = 0; precedent < i; precedent++) {
      if (donneesPureControl.aEnvoyer[precedent] &&
          donneesPureControl.identifiants[precedent] == identifiant) {
        identifiantDejaUtilise = true;
        break;
      }
    }

    if (identifiantDejaUtilise) {
      continue;
    }

    donneesPureControl.identifiants[i] = identifiant;
    donneesPureControl.temperatures[i] = temperature[canal];
    donneesPureControl.aEnvoyer[i] = true;
    nombreValeurs++;
  }
  if (nombreValeurs == 0) return;

  dernierEnvoiPureControlMillis = maintenant;
  tachePureControlActive = true;
  const BaseType_t resultatTache = xTaskCreatePinnedToCore(
    TacheEnvoiPureControl,
    "PureControl",
    PURECONTROL_TAILLE_PILE,
    nullptr,
    1,
    nullptr,
    0);
  if (resultatTache != pdPASS) {
    tachePureControlActive = false;
    Serial.println("Echec : impossible de créer la tâche d'envoi PureControl.");
  }
}

void TacheEnvoiPureControlPellets(void *) {
  double totalPellets;
  if (LireTotalPellets(donneesPelletsPureControl.ip, totalPellets)) {
    const bool nouvelleReference =
      !referenceTotalPelletsInitialisee ||
      derniereIPPellets != donneesPelletsPureControl.ip ||
      dernierIdentifiantPellets != donneesPelletsPureControl.identifiant ||
      dernierePeriodePellets != donneesPelletsPureControl.periodeMinutes ||
      donneesPelletsPureControl.horodatage - heureDernierTotalPellets <= 0 ||
      donneesPelletsPureControl.horodatage - heureDernierTotalPellets >
        static_cast<time_t>(donneesPelletsPureControl.periodeMinutes * 60UL + 10UL);

    if (nouvelleReference || totalPellets < dernierTotalPellets) {
      dernierTotalPellets = totalPellets;
      heureDernierTotalPellets = donneesPelletsPureControl.horodatage;
      derniereIPPellets = donneesPelletsPureControl.ip;
      dernierIdentifiantPellets = donneesPelletsPureControl.identifiant;
      dernierePeriodePellets = donneesPelletsPureControl.periodeMinutes;
      referenceTotalPelletsInitialisee = true;
      Serial.println("PureControl pellets : total de référence actualisé.");
    } else {
      const String identifiants[] = { donneesPelletsPureControl.identifiant };
      const double valeurs[] = { totalPellets - dernierTotalPellets };
      if (EnvoyerMesuresPureControl(donneesPelletsPureControl.token,
                                    donneesPelletsPureControl.horodatage,
                                    identifiants, valeurs, 1)) {
        dernierTotalPellets = totalPellets;
        heureDernierTotalPellets = donneesPelletsPureControl.horodatage;
      }
    }
  }

  tachePelletsPureControlActive = false;
  vTaskDelete(nullptr);
}

void GestionPelletsPureControl(unsigned long maintenant) {
  if (PureControlPelletPeriodeMinutes == 0 ||
      !IdentifiantPureControlValide(PureControlPelletId) ||
      !TokenPureControlValide(PureControlApiToken) ||
      ModeReseau != 0 ||
      !HeureValide ||
      tachePelletsPureControlActive) {
    return;
  }

  const unsigned long periodeMillis =
    static_cast<unsigned long>(PureControlPelletPeriodeMinutes) * 60000UL;
  if (envoiPelletsPureControlPlanifie &&
      maintenant - dernierEnvoiPelletsPureControlMillis < periodeMillis) {
    return;
  }

  const time_t horodatage = time(nullptr);
  if (horodatage < 1600000000) {
    return;
  }

  donneesPelletsPureControl.token = PureControlApiToken;
  donneesPelletsPureControl.ip = PureControlPelletIP;
  donneesPelletsPureControl.identifiant = PureControlPelletId;
  donneesPelletsPureControl.periodeMinutes = PureControlPelletPeriodeMinutes;
  donneesPelletsPureControl.horodatage = horodatage;
  dernierEnvoiPelletsPureControlMillis = maintenant;
  envoiPelletsPureControlPlanifie = true;
  tachePelletsPureControlActive = true;

  const BaseType_t resultatTache = xTaskCreatePinnedToCore(
    TacheEnvoiPureControlPellets,
    "PureControlPellets",
    PURECONTROL_TAILLE_PILE,
    nullptr,
    1,
    nullptr,
    0);
  if (resultatTache != pdPASS) {
    tachePelletsPureControlActive = false;
    envoiPelletsPureControlPlanifie = false;
    Serial.println("Echec : impossible de créer la tâche PureControl pellets.");
  }
}

void GestionPureControl(unsigned long maintenant) {
  GestionTemperaturesPureControl(maintenant);
  GestionPelletsPureControl(maintenant);
}
