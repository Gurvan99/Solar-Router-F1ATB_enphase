// ******************************************************
// * Client d'un compteur Zendure 3CT                  *
// * HTTP simple, sans authentification ni TLS :        *
// *   GET http://<IP>/properties/report                *
// * Seule la phase A (a_aprt_power) sert au routage ;    *
// * b_aprt_power/c_aprt_power/total_power sont ignorés   *
// * pour le calcul et ne sont plus affichés. L'appareil *
// * ne fournit pas de tension, fixée arbitrairement à     *
// * 220V.                                                *
// ******************************************************
#include "ZendureReserve.h"
#include "ZendureSolaire.h"
#include "ReseauBorne.h"

static unsigned long DernierTempsZendureSolaire = 0;
static bool ZendureSolairePrecedenteValide = false;
static unsigned long DernierTempsZendureBatterie = 0;
static bool ZendureBatteriePrecedenteValide = false;

void ReinitialiserIntegrationZendureSolaire() {
  DernierTempsZendureSolaire = 0;
  ZendureSolairePrecedenteValide = false;
}

void EnregistrerPuissanceSolaireZendure(float puissanceW) {
  const unsigned long maintenant = millis();
  if (ZendureSolairePrecedenteValide) {
    ZendureSolaire::IntegrerEnergie(
        EnergieSolaireZendureJourWh, puissanceW,
        maintenant - DernierTempsZendureSolaire);
  }
  DernierTempsZendureSolaire = maintenant;
  ZendureSolairePrecedenteValide = true;
  EnergieSolaireZendureValide = true;
}

void ReinitialiserIntegrationZendureBatterie() {
  DernierTempsZendureBatterie = 0;
  ZendureBatteriePrecedenteValide = false;
}

void EnregistrerPuissanceBatterieZendure(float puissanceW) {
  const unsigned long maintenant = millis();
  if (ZendureBatteriePrecedenteValide) {
    ZendureSolaire::IntegrerEnergie(
        EnergieBatterieZendureJourWh, puissanceW,
        maintenant - DernierTempsZendureBatterie);
  }
  DernierTempsZendureBatterie = maintenant;
  ZendureBatteriePrecedenteValide = true;
  EnergieBatterieZendureValide = true;
}

// Lit la réponse jusqu'à sa fin effective (Content-Length ou JSON complet), la fermeture par
// l'appareil ou le délai : l'attente systématique de la fermeture coûtait ~1 s (3CT) et
// 5 s (batterie) par lecture. Les '\r' sont ignorés comme avec l'ancien readStringUntil.
bool LireReponseZendure(WiFiClient &client, String &donnees, unsigned long delaiMs) {
  FinReponseHTTP fin;
  uint8_t tampon[128];
  const unsigned long debut = millis();
  while (millis() - debut < delaiMs) {
    const int disponibles = client.available();
    if (disponibles > 0) {
      const int lus = client.read(tampon, disponibles < (int)sizeof(tampon) ? disponibles : sizeof(tampon));
      for (int i = 0; i < lus; i++) {
        const char c = static_cast<char>(tampon[i]);
        fin.Ajouter(c);
        if (c != '\r') donnees += c;
      }
      if (fin.Complete()) return true;
    } else if (!client.connected()) {
      return fin.Complete();
    } else {
      delay(1);
    }
  }
  return false;
}

void LectureZendure3CT() {
  DIAGNOSTIC_CHRONO(Zendure);
  static unsigned long LastZendureMillis = 0;  // pour l'intégration logicielle de l'énergie
  // Initialisation des mesures batterie comme invalides
  PowerSecteur = -1;
  PwBattery = 0;
  ZendurePowerValide = false;
  ZendurePuissanceBatterieValide = false;
  PwBatteryCharge = -1;
  BatteryStatus = -1;
  ZendurePuissanceSolaire = -1;
  ZendurePuissanceSolaireValide = false;

  String Zendure_Data = "";
  WiFiClient clientESP_RMS;
  String host = IP2String(RMSextIP);

  {
    DIAGNOSTIC_CHRONO(Connexion3CT);
    if (!clientESP_RMS.connect(host.c_str(), 80, 3000)) {
      DIAGNOSTIC_ERREUR(Reessai3CT);
      delay(500);
      if (!clientESP_RMS.connect(host.c_str(), 80, 3000)) {
        DIAGNOSTIC_ERREUR(Connexion3CT);
        clientESP_RMS.stop();
        ReinitialiserIntegrationZendureSolaire();
        ReinitialiserIntegrationZendureBatterie();
        delay(100);
        StockMessage("connection to Zendure 3CT failed : " + host);
        return;
      }
    }
  }

  String url = "/properties/report";
  clientESP_RMS.print(String("GET ") + url + " HTTP/1.1\r\n" + "Host: " + host + "\r\n" + "Connection: close\r\n\r\n");
  unsigned long timeout = millis();
  {
    DIAGNOSTIC_CHRONO(Attente3CT);
    while (clientESP_RMS.available() == 0) {
      if (millis() - timeout > 5000) {
        DIAGNOSTIC_ERREUR(Timeout3CT);
        StockMessage("client Zendure 3CT Timeout ! : " + host);
        clientESP_RMS.stop();
        ReinitialiserIntegrationZendureSolaire();
        ReinitialiserIntegrationZendureBatterie();
        delay(100);
        return;
      }
    }
  }
  // Lecture des données brutes distantes
  {
    DIAGNOSTIC_CHRONO(Lecture3CT);
    Zendure_Data.reserve(512);
    LireReponseZendure(clientESP_RMS, Zendure_Data, 5000);
  }
  clientESP_RMS.stop();
  DIAGNOSTIC_OCTETS(false, Zendure_Data.length());

  int p = Zendure_Data.indexOf("{");

  if (p < 0 || Zendure_Data.indexOf("a_aprt_power") < 0) {
    DIAGNOSTIC_ERREUR(Reponse3CT);
    StockMessage("Réponse Zendure 3CT invalide : " + host);
    ReinitialiserIntegrationZendureSolaire();
    ReinitialiserIntegrationZendureBatterie();
    return;
  }
  float Pw;
  {
    DIAGNOSTIC_CHRONO(Analyse3CT);
    Zendure_Data = Zendure_Data.substring(p);
    Pw = PfloatMax(ValJson("a_aprt_power", Zendure_Data));
    PowerSecteur = Pw;
    ZendurePowerValide = true;
  }

  // Lecture de la batterie Zendure (SolarFlow) si son IP est définie
  if (ZendureBatteryIP > 0) {
    String Battery_Data = "";
    String batteryHost = IP2String(ZendureBatteryIP);
    bool batterieConnectee;
    {
      DIAGNOSTIC_CHRONO(ConnexionBatterie);
      batterieConnectee = clientESP_RMS.connect(batteryHost.c_str(), 80, 3000);
    }
    if (!batterieConnectee) {
      DIAGNOSTIC_ERREUR(ConnexionBatterie);
      ReinitialiserIntegrationZendureSolaire();
      ReinitialiserIntegrationZendureBatterie();
      StockMessage("connection to Zendure batterie failed : " + batteryHost);
    } else {
      clientESP_RMS.print(String("GET ") + url + " HTTP/1.1\r\n" + "Host: " + batteryHost + "\r\n" + "Connection: close\r\n\r\n");
      timeout = millis();
      bool timeoutBatterie = false;
      {
        DIAGNOSTIC_CHRONO(AttenteBatterie);
        while (clientESP_RMS.available() == 0) {
          if (millis() - timeout > 5000) {
            timeoutBatterie = true;
            break;
          }
          delay(1);
        }
      }
      if (timeoutBatterie) {
        DIAGNOSTIC_ERREUR(TimeoutBatterie);
        ReinitialiserIntegrationZendureSolaire();
        ReinitialiserIntegrationZendureBatterie();
        StockMessage("Timeout batterie Zendure : " + batteryHost);
      } else {
        // Le corps JSON peut arriver après les en-têtes HTTP (tampon momentanément vide) :
        // le lecteur attend la fin effective de la réponse, pas seulement un tampon vide.
        DIAGNOSTIC_CHRONO(LectureBatterie);
        Battery_Data.reserve(1536);
        LireReponseZendure(clientESP_RMS, Battery_Data, 5000);
      }
      clientESP_RMS.stop();
      DIAGNOSTIC_OCTETS(true, Battery_Data.length());

      p = Battery_Data.indexOf("{");
      if (!timeoutBatterie && p >= 0) {
        if (ZendureSolaire::LirePuissance(
                Battery_Data.c_str() + p, ZendurePuissanceSolaire)) {
          ZendurePuissanceSolaireValide = true;
          EnregistrerPuissanceSolaireZendure(ZendurePuissanceSolaire);
        } else {
          DIAGNOSTIC_ERREUR(ReponseBatterie);
          ReinitialiserIntegrationZendureSolaire();
          StockMessage("solarInputPower absent ou invalide : " + batteryHost);
        }
      } else {
        ReinitialiserIntegrationZendureSolaire();
      }

      if (!timeoutBatterie && p >= 0) {
        DIAGNOSTIC_CHRONO(AnalyseBatterie);
        String json = Battery_Data.substring(p);
        float puissanceBatterie;
        if (ZendureSolaire::LirePuissance(
                json.c_str(), "packInputPower", puissanceBatterie)) {
          PwBattery = PfloatMax(puissanceBatterie);
          ZendurePuissanceBatterieValide = true;
        } else {
          DIAGNOSTIC_ERREUR(ReponseBatterie);
          StockMessage("packInputPower absent ou invalide : " + batteryHost);
        }
        if (ZendureSolaire::LirePuissance(
                json.c_str(), "outputHomePower", puissanceBatterie)) {
          EnregistrerPuissanceBatterieZendure(
              PfloatMax(puissanceBatterie));
        } else {
          ReinitialiserIntegrationZendureBatterie();
          DIAGNOSTIC_ERREUR(ReponseBatterie);
          StockMessage("outputHomePower absent ou invalide : " + batteryHost);
        }
        PwBatteryCharge = PfloatMax(ValJson("outputPackPower", json));
        int niveauBatterie;
        if (ZendureReserve::LireElectricLevel(json.c_str(), niveauBatterie)) {
          BatteryStatus = niveauBatterie;
        } else {
          DIAGNOSTIC_ERREUR(NiveauBatterie);
          StockMessage("electricLevel absent ou invalide (attendu 0-100) : " + batteryHost);
        }
      } else if (!timeoutBatterie) {
        ReinitialiserIntegrationZendureBatterie();
        DIAGNOSTIC_ERREUR(ReponseBatterie);
        StockMessage("Réponse batterie Zendure invalide : " + batteryHost + " (" + String(Battery_Data.length()) + " octets reçus)");
      }
    }
  } else {
    ReinitialiserIntegrationZendureSolaire();
    ReinitialiserIntegrationZendureBatterie();
  }
  String puissancePack = ZendurePuissanceBatterieValide
      ? String(PwBattery, 1) + " W"
      : "Indisponible";
  String puissanceCharge = PwBatteryCharge >= 0
      ? String(PwBatteryCharge, 1) + " W"
      : "Indisponible";
  String niveauBatterie = BatteryStatus >= 0
      ? String(BatteryStatus) + " %"
      : "Indisponible";
  Zendure_dataBrute = "<strong>Zendure 3CT</strong><br>PowerSecteur : " + String(PowerSecteur, 1) +
      " W<br>PwBattery : " + puissancePack +
      "<br>PwBatteryCharge : " + puissanceCharge +
      "<br>BatteryStatus : " + niveauBatterie;
  float voltage = 220;

  // La puissance packInputPower est ajoutée à la puissance secteur pour le routage.
  float PwRoutage = Pw + PwBattery;
  // static int cptTraceZendure = 0;  // trace de mise au point, limitée aux 100 premières lectures
  // if (cptTraceZendure < 100) {
  //   cptTraceZendure++;
  //   TelnetPrintln("Zendure " + String(cptTraceZendure) + " : PwRoutage=" + String(PwRoutage) + " Pw=" + String(Pw) + " PwBattery=" + String(PwBattery));
  // }
  if (PwRoutage >= 0) {
    PuissanceS_M_inst = PwRoutage;
    PuissanceI_M_inst = 0;
  } else {
    PuissanceS_M_inst = 0;
    PuissanceI_M_inst = -PwRoutage;
  }
  // Pas de facteur de puissance fourni par ce compteur : pas de puissance apparente calculable.
  PVAS_M_inst = 0;
  PVAI_M_inst = 0;
  Tension_M = voltage;
  PowerFactor_M = 0;

  // Intégration logicielle de l'énergie active à partir de la puissance instantanée : ce
  // compteur ne fournit pas de compteur d'énergie cumulée (contrairement à HomeWizard/Shelly),
  // on réutilise donc le mécanisme déjà en place pour UxI (EASfloat/EAIfloat).
  unsigned long tps = millis();
  if (LastZendureMillis > 0) {
    float deltaH = float(tps - LastZendureMillis) / 3600000.0;  // heures écoulées depuis le dernier appel
    if (Pw >= 0) {
      EASfloat += Pw * deltaH;
    } else {
      EAIfloat += -Pw * deltaH;
    }
  }
  LastZendureMillis = tps;
  Energie_M_Soutiree = long(EASfloat);
  Energie_M_Injectee = long(EAIfloat);
  Energie_M_Soutiree_double = EASfloat;  // pour persistance en flash, cf. Stockage.ino
  Energie_M_Injectee_double = EAIfloat;

  filtre_puissance();
  Pva_valide = true;
  PuissanceRecue = true;  // Reset du Watchdog à chaque trame Zendure reçue
  EnergieActiveValide = true;
  if (cptLEDyellow > 30) {
    cptLEDyellow = 4;
  }
}
