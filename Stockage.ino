// Stockage.ino

#include <Arduino.h>
#include <limits.h>
#include <math.h>
#include "ZendureSolaire.h"
String Record_Conf = "";
String SansAccentsCSV(String texte);
static String DateJourneeCumulsOuverture = "";
static unsigned long DerniereTentativeCumulsOuvertureMillis = 0;
static const char *FichierCumulsPellets = "/cumuls_pellets.json";
static const char *FichierCumulsPelletsTemp = "/cumuls_pellets.tmp";

struct EtatHistoriquePellets {
  bool referenceValide = false;
  double dernierTotal = 0;
  String dateDerniereReference;
  double cumulJour = 0;
  String dateCumulJour;
  bool cumulJourValide = false;
};

static EtatHistoriquePellets EtatPellets;
static bool EtatPelletsCharge = false;

bool DateHistoriquePelletsValide(const String &date) {
  if (date.length() != 8) return false;
  for (size_t i = 0; i < date.length(); i++) {
    if (date[i] < '0' || date[i] > '9') return false;
  }
  return true;
}

void ChargerEtatHistoriquePellets() {
  if (EtatPelletsCharge) return;
  EtatPelletsCharge = true;
  if (!LittleFS.exists(FichierCumulsPellets)) return;

  File fichier = LittleFS.open(FichierCumulsPellets, "r");
  if (!fichier) {
    Serial.println("Erreur d'ouverture du fichier de cumul pellets");
    StockMessage("Erreur de lecture du cumul pellets");
    return;
  }

  JsonDocument document;
  DeserializationError erreur = deserializeJson(document, fichier);
  fichier.close();
  if (erreur ||
      !document["dernierTotal"].is<double>() ||
      !document["dateDerniereReference"].is<const char *>() ||
      !document["cumulJour"].is<double>() ||
      !document["dateCumulJour"].is<const char *>() ||
      !document["cumulJourValide"].is<bool>()) {
    Serial.println("Fichier de cumul pellets invalide; une nouvelle référence sera nécessaire");
    StockMessage("Cumul pellets invalide, nouvelle référence requise");
    return;
  }

  EtatHistoriquePellets etat;
  etat.dernierTotal = document["dernierTotal"].as<double>();
  etat.dateDerniereReference = document["dateDerniereReference"].as<String>();
  etat.cumulJour = document["cumulJour"].as<double>();
  etat.dateCumulJour = document["dateCumulJour"].as<String>();
  etat.cumulJourValide = document["cumulJourValide"].as<bool>();
  etat.referenceValide = true;
  if (!isfinite(etat.dernierTotal) || etat.dernierTotal < 0 ||
      !isfinite(etat.cumulJour) || etat.cumulJour < 0 ||
      !DateHistoriquePelletsValide(etat.dateDerniereReference) ||
      !DateHistoriquePelletsValide(etat.dateCumulJour)) {
    Serial.println("Valeurs hors limites dans le fichier de cumul pellets");
    StockMessage("Cumul pellets invalide, nouvelle référence requise");
    return;
  }
  EtatPellets = etat;
}

bool EnregistrerEtatHistoriquePellets(double dernierTotal,
                                      const String &dateDerniereReference,
                                      double cumulJour,
                                      const String &dateCumulJour,
                                      bool cumulJourValide) {
  JsonDocument document;
  document["dernierTotal"] = dernierTotal;
  document["dateDerniereReference"] = dateDerniereReference;
  document["cumulJour"] = cumulJour;
  document["dateCumulJour"] = dateCumulJour;
  document["cumulJourValide"] = cumulJourValide;

  String contenu;
  serializeJson(document, contenu);
  File fichier = LittleFS.open(FichierCumulsPelletsTemp, FILE_WRITE);
  if (!fichier) {
    Serial.println("Erreur d'ouverture du fichier temporaire de cumul pellets");
    StockMessage("Erreur d'écriture du cumul pellets");
    return false;
  }
  size_t ecrits = fichier.print(contenu);
  fichier.close();
  if (ecrits != contenu.length() ||
      !LittleFS.rename(FichierCumulsPelletsTemp, FichierCumulsPellets)) {
    LittleFS.remove(FichierCumulsPelletsTemp);
    Serial.println("Erreur d'enregistrement du cumul pellets");
    StockMessage("Erreur d'écriture du cumul pellets");
    return false;
  }
  return true;
}

int NombreColonnesAvantPellets(const String &entete) {
  int positionPellets = entete.indexOf("Pellets consommes (kg)");
  if (positionPellets < 0) {
    positionPellets = entete.indexOf("Pellets consommés (kg)");
  }
  if (positionPellets < 0) return -1;

  int nombreSeparateurs = 0;
  for (int i = 0; i < positionPellets; i++) {
    if (entete[i] == ',') nombreSeparateurs++;
  }
  return nombreSeparateurs;
}

String MettreValeurPelletsDansLigne(const String &ligne, bool colonneExistante,
                                    const String &valeur, const String &entete) {
  const int nombreSeparateurs = NombreColonnesAvantPellets(entete);
  if (nombreSeparateurs < 0) return "";
  int position = -1;
  for (int i = 0; i < nombreSeparateurs; i++) {
    position = ligne.indexOf(',', position + 1);
    if (position < 0) return "";
  }
  position++;
  if (colonneExistante) {
    int fin = ligne.indexOf(',', position);
    if (fin < 0) return "";
    return ligne.substring(0, position) + valeur + ligne.substring(fin);
  }
  return ligne.substring(0, position) + valeur + "," + ligne.substring(position);
}

bool EnteteContientColonnePellets(const String &entete) {
  return entete.indexOf("Pellets consommés (kg)") >= 0 ||
         entete.indexOf("Pellets consommes (kg)") >= 0;
}

String EnteteHistoriqueAvecPellets(const String &entete, const String &enteteParDefaut) {
  if (EnteteContientColonnePellets(entete)) return entete;
  String resultat = entete;
  if (resultat.indexOf(",Heure Déci. ,Message") >= 0) {
    resultat.replace(",Heure Déci. ,Message",
                     ",Pellets consommes (kg),Heure Déci. ,Message");
    return resultat;
  }
  if (resultat.indexOf(",Heure Deci. ,Message") >= 0) {
    resultat.replace(",Heure Deci. ,Message",
                     ",Pellets consommes (kg),Heure Deci. ,Message");
    return resultat;
  }
  return enteteParDefaut;
}

bool MettreAJourLigneHistoriquePellets(const String &date, const String &valeur,
                                       const String &nouvelEntete) {
  String nomFichier = "/Mois_Wh_" + date.substring(0, 6) + ".csv";
  String nomTemporaire = nomFichier + ".tmp";
  bool sourceExiste = LittleFS.exists(nomFichier);
  File source;
  if (sourceExiste) {
    source = LittleFS.open(nomFichier, "r");
    if (!source) {
      Serial.println("Erreur d'ouverture du CSV pour corriger les pellets");
      StockMessage("Erreur de correction de l'historique pellets");
      return false;
    }
  }

  LittleFS.remove(nomTemporaire);
  File temporaire = LittleFS.open(nomTemporaire, FILE_WRITE);
  if (!temporaire) {
    if (source) source.close();
    Serial.println("Erreur d'ouverture du CSV temporaire pour les pellets");
    StockMessage("Erreur de correction de l'historique pellets");
    return false;
  }

  bool ecritureValide = true;
  String enteteSource = "";
  String enteteSortie = "";
  String entetesEnAttente = "";
  String ligneCible = "";
  String enteteCible = "";
  bool ligneCibleEnAttente = false;
  bool correctionEcrite = false;
  const long dateNumerique = date.toInt();

  auto ecrire = [&](const String &texte) {
    if (!ecritureValide) return;
    if (temporaire.print(texte) != texte.length()) ecritureValide = false;
  };
  auto ecrireEnteteEtCorrection = [&](const String &ligne, bool enteteAvecPellets,
                                      const String &enteteCorrection) {
    if (enteteSortie != enteteCorrection) {
      ecrire(enteteCorrection + "\r\n");
      enteteSortie = enteteCorrection;
    }
    String ligneCorrigee =
        MettreValeurPelletsDansLigne(ligne, enteteAvecPellets, valeur,
                                     enteteCorrection);
    if (ligneCorrigee == "") {
      ecritureValide = false;
      return;
    }
    ecrire(ligneCorrigee + "\r\n");
    correctionEcrite = true;
  };

  while (sourceExiste && source.available() && ecritureValide) {
    String ligne = source.readStringUntil('\n');
    ligne.trim();
    if (ligne.startsWith("Date,")) {
      if (ligneCibleEnAttente) {
        entetesEnAttente += ligne + "\r\n";
        enteteSource = ligne;
      } else {
        enteteSource = ligne;
        enteteSortie = ligne;
        ecrire(ligne + "\r\n");
      }
      continue;
    }

    int separateur = ligne.indexOf(',');
    String dateLigne = separateur > 0 ? ligne.substring(0, separateur) : "";
    if (DateHistoriquePelletsValide(dateLigne)) {
      const long dateLigneNumerique = dateLigne.toInt();
      if (dateLigne == date) {
        if (ligneCibleEnAttente) {
          ecrire(ligneCible + "\r\n");
          ecrire(entetesEnAttente);
          entetesEnAttente = "";
          enteteSortie = enteteSource;
        }
        ligneCible = ligne;
        enteteCible = enteteSource;
        ligneCibleEnAttente = true;
        continue;
      }

      if (ligneCibleEnAttente) {
        if (dateLigneNumerique > dateNumerique) {
          ecrireEnteteEtCorrection(
            ligneCible,
            EnteteContientColonnePellets(enteteCible),
            EnteteHistoriqueAvecPellets(enteteCible, nouvelEntete));
        } else {
          ecrire(ligneCible + "\r\n");
        }
        ecrire(entetesEnAttente);
        entetesEnAttente = "";
        enteteSortie = enteteSource;
        ligneCibleEnAttente = false;
      } else if (dateLigneNumerique > dateNumerique && !correctionEcrite) {
          ecrireEnteteEtCorrection(
            date + ",,,,,,Recuperation pellets apres redemarrage", false,
            nouvelEntete);
      }
    }
    ecrire(ligne + "\r\n");
  }

  if (ligneCibleEnAttente && ecritureValide) {
    ecrireEnteteEtCorrection(
      ligneCible,
      EnteteContientColonnePellets(enteteCible),
      EnteteHistoriqueAvecPellets(enteteCible, nouvelEntete));
    ecrire(entetesEnAttente);
  } else if (!correctionEcrite && ecritureValide) {
    ecrireEnteteEtCorrection(
      date + ",,,,,,Recuperation pellets apres redemarrage", false,
      nouvelEntete);
  }

  if (source) source.close();
  temporaire.close();
  if (!ecritureValide || !LittleFS.rename(nomTemporaire, nomFichier)) {
    LittleFS.remove(nomTemporaire);
    Serial.println("Erreur d'écriture du CSV corrigé pour les pellets");
    StockMessage("Erreur de correction de l'historique pellets");
    return false;
  }
  return true;
}

bool ActualiserConsommationPellets(const String &dateLigne, String &valeurCSV,
                                   String &compteurCSV,
                                   bool &nouveauReleveValide,
                                   const String &enteteCSV) {
  ChargerEtatHistoriquePellets();
  nouveauReleveValide = false;
  compteurCSV = "";
  String dateReleve = DateHistoriquePelletsValide(DateAMJ) ? DateAMJ : dateLigne;
  if (!DateHistoriquePelletsValide(dateReleve)) return false;

  double totalPellets;
  if (!LireTotalPellets(PureControlPelletIP, totalPellets)) {
    if (EtatPellets.cumulJourValide &&
        EtatPellets.dateCumulJour != dateLigne &&
        !MettreAJourLigneHistoriquePellets(
          EtatPellets.dateCumulJour, String(EtatPellets.cumulJour, 2), enteteCSV)) {
      return false;
    }
    if (EtatPellets.cumulJourValide && EtatPellets.dateCumulJour == dateLigne) {
      valeurCSV = String(EtatPellets.cumulJour, 2);
      return true;
    }
    return false;
  }
  compteurCSV = String(totalPellets, 2);

  EtatHistoriquePellets prochainEtat = EtatPellets;
  if (!prochainEtat.referenceValide) {
    prochainEtat.cumulJour = 0;
    prochainEtat.dateCumulJour = dateReleve;
    prochainEtat.cumulJourValide = false;
    prochainEtat.referenceValide = true;
  } else {
    if (prochainEtat.dateCumulJour != prochainEtat.dateDerniereReference) {
      if (prochainEtat.cumulJourValide &&
          !MettreAJourLigneHistoriquePellets(
            prochainEtat.dateCumulJour, String(prochainEtat.cumulJour, 2), enteteCSV)) {
        return false;
      }
      prochainEtat.cumulJour = 0;
      prochainEtat.dateCumulJour = prochainEtat.dateDerniereReference;
      prochainEtat.cumulJourValide = false;
    }
    if (totalPellets >= prochainEtat.dernierTotal) {
      prochainEtat.cumulJour += totalPellets - prochainEtat.dernierTotal;
      prochainEtat.cumulJourValide = true;
    } else {
      Serial.println("Compteur pellets en baisse; réinitialisation de la référence");
    }
  }

  const bool cumulPourAutreJour = prochainEtat.cumulJourValide &&
    prochainEtat.dateCumulJour != dateLigne;
  if (cumulPourAutreJour) {
    if (!MettreAJourLigneHistoriquePellets(
          prochainEtat.dateCumulJour, String(prochainEtat.cumulJour, 2), enteteCSV)) {
      return false;
    }
    prochainEtat.cumulJour = 0;
    prochainEtat.dateCumulJour = dateReleve;
    prochainEtat.cumulJourValide = false;
  }
  prochainEtat.dernierTotal = totalPellets;
  prochainEtat.dateDerniereReference = dateReleve;

  if (!EnregistrerEtatHistoriquePellets(prochainEtat.dernierTotal,
                                        prochainEtat.dateDerniereReference,
                                        prochainEtat.cumulJour,
                                        prochainEtat.dateCumulJour,
                                        prochainEtat.cumulJourValide)) {
    if (EtatPellets.cumulJourValide && EtatPellets.dateCumulJour == dateLigne) {
      valeurCSV = String(EtatPellets.cumulJour, 2);
      return true;
    }
    return false;
  }

  EtatPellets = prochainEtat;
  nouveauReleveValide = true;
  if (EtatPellets.cumulJourValide && EtatPellets.dateCumulJour == dateLigne) {
    valeurCSV = String(EtatPellets.cumulJour, 2);
    return true;
  }
  return false;
}

bool LireConsommationPelletsJour(double &consommation) {
  ChargerEtatHistoriquePellets();
  if (!DateHistoriquePelletsValide(DateAMJ) ||
      !EtatPellets.cumulJourValide ||
      EtatPellets.dateCumulJour != DateAMJ ||
      !isfinite(EtatPellets.cumulJour) ||
      EtatPellets.cumulJour < 0) {
    return false;
  }
  consommation = EtatPellets.cumulJour;
  return true;
}

bool LireDernierCompteurPellets(double &compteur) {
  ChargerEtatHistoriquePellets();
  if (!EtatPellets.referenceValide ||
      !isfinite(EtatPellets.dernierTotal) ||
      EtatPellets.dernierTotal < 0) {
    return false;
  }
  compteur = EtatPellets.dernierTotal;
  return true;
}

String DateOperationnelleCumulsOuverture() {
  time_t maintenant;
  time(&maintenant);
  struct tm heureLocale;
  if (!localtime_r(&maintenant, &heureLocale) || heureLocale.tm_year < 120) return "";

  char date[9];
  if (strftime(date, sizeof(date), "%Y%m%d", &heureLocale) != 8) return "";
  return String(date);
}

bool EnregistrerCumulsOuverture() {
  String date = DateOperationnelleCumulsOuverture();
  if (date == "") return false;
  if (NbActions < 0 || NbActions > LES_ACTIONS_LENGTH) {
    Serial.println("Nombre d'actions invalide pour la sauvegarde des cumuls d'ouverture");
    StockMessage("Cumuls d'ouverture non sauvegardés");
    return false;
  }

  JsonDocument document;
  document["dateJournee"] = date;
  JsonArray actions = document["actions"].to<JsonArray>();
  for (int i = 0; i < NbActions; i++) {
    float total = LesActions[i].H_Ouvre;
    float routage = LesActions[i].H_OuvreRoutage;
    float force = LesActions[i].H_OuvreForce;
    if (!isfinite(total) || !isfinite(routage) || !isfinite(force) ||
        total < 0 || routage < 0 || force < 0 ||
        total > 25 || routage > 25 || force > 25) {
      Serial.println("Valeur hors limites, cumuls d'ouverture non sauvegardés");
      StockMessage("Cumuls d'ouverture non sauvegardés");
      return false;
    }

    JsonObject action = actions.add<JsonObject>();
    action["total"] = total;
    action["routage"] = routage;
    action["force"] = force;
  }

  File fichier = LittleFS.open("/cumuls_ouverture.json", FILE_WRITE);
  if (!fichier) {
    Serial.println("Erreur d'ouverture du fichier cumuls_ouverture.json en écriture");
    StockMessage("Erreur d'écriture des cumuls d'ouverture");
    return false;
  }

  String contenu;
  serializeJson(document, contenu);
  size_t ecrits = fichier.print(contenu);
  fichier.close();
  if (ecrits != contenu.length()) {
    Serial.println("Erreur d'écriture du fichier cumuls_ouverture.json");
    StockMessage("Erreur d'écriture des cumuls d'ouverture");
    return false;
  }

  DateJourneeCumulsOuverture = date;
  DerniereTentativeCumulsOuvertureMillis = millis();
  return true;
}

void LireCumulsOuverture(const String &dateAttendue) {
  if (!LittleFS.exists("/cumuls_ouverture.json")) return;

  File fichier = LittleFS.open("/cumuls_ouverture.json", "r");
  if (!fichier) {
    Serial.println("Erreur d'ouverture du fichier cumuls_ouverture.json en lecture");
    StockMessage("Erreur de lecture des cumuls d'ouverture");
    return;
  }

  JsonDocument document;
  DeserializationError erreur = deserializeJson(document, fichier);
  fichier.close();
  if (erreur) {
    Serial.print("Erreur de parsing de cumuls_ouverture.json: ");
    Serial.println(erreur.c_str());
    StockMessage("Erreur de lecture des cumuls d'ouverture");
    return;
  }

  if (!document["dateJournee"].is<const char *>()) {
    Serial.println("Date manquante ou invalide dans cumuls_ouverture.json");
    StockMessage("Cumuls d'ouverture sauvegardés invalides");
    return;
  }
  if (document["dateJournee"].as<String>() != dateAttendue) {
    Serial.println("Sauvegarde des cumuls d'ouverture d'une autre journée ignorée");
    return;
  }

  JsonArrayConst actions = document["actions"].as<JsonArrayConst>();
  if (NbActions < 0 || NbActions > LES_ACTIONS_LENGTH ||
      actions.isNull() || actions.size() != NbActions) {
    Serial.println("Nombre d'actions invalide dans cumuls_ouverture.json");
    StockMessage("Cumuls d'ouverture sauvegardés invalides");
    return;
  }

  float total[LES_ACTIONS_LENGTH];
  float routage[LES_ACTIONS_LENGTH];
  float force[LES_ACTIONS_LENGTH];
  for (int i = 0; i < NbActions; i++) {
    JsonObjectConst action = actions[i];
    if (!action["total"].is<float>() || !action["routage"].is<float>() || !action["force"].is<float>()) {
      Serial.println("Valeur manquante ou invalide dans cumuls_ouverture.json");
      StockMessage("Cumuls d'ouverture sauvegardés invalides");
      return;
    }

    total[i] = action["total"].as<float>();
    routage[i] = action["routage"].as<float>();
    force[i] = action["force"].as<float>();
    if (!isfinite(total[i]) || !isfinite(routage[i]) || !isfinite(force[i]) ||
        total[i] < 0 || routage[i] < 0 || force[i] < 0 ||
        total[i] > 25 || routage[i] > 25 || force[i] > 25) {
      Serial.println("Valeur hors limites dans cumuls_ouverture.json");
      StockMessage("Cumuls d'ouverture sauvegardés invalides");
      return;
    }
  }

  for (int i = 0; i < NbActions; i++) {
    LesActions[i].H_Ouvre = total[i];
    LesActions[i].H_OuvreRoutage = routage[i];
    LesActions[i].H_OuvreForce = force[i];
  }
  Serial.println("Cumuls d'ouverture restaurés");
}

void GestionCumulsOuverture(unsigned long maintenant) {
  if (!HeureValide) return;

  String date = DateOperationnelleCumulsOuverture();
  if (date == "") return;

  if (date != DateJourneeCumulsOuverture) {
    if (DateJourneeCumulsOuverture != "") return;
    DateJourneeCumulsOuverture = date;
    LireCumulsOuverture(date);
    DerniereTentativeCumulsOuvertureMillis = maintenant;
  }

  if (maintenant - DerniereTentativeCumulsOuvertureMillis >= 600000) {
    DerniereTentativeCumulsOuvertureMillis = maintenant;
    EnregistrerCumulsOuverture();
  }
}

void FinaliserNouvelleJourneeCumulsOuverture(unsigned long maintenant) {
  if (!HeureValide || DateJourneeCumulsOuverture == "") return;

  String date = DateOperationnelleCumulsOuverture();
  if (date == "" || date == DateJourneeCumulsOuverture) return;

  for (int i = 0; i < LES_ACTIONS_LENGTH; i++) {
    LesActions[i].H_Ouvre = 0;
    LesActions[i].H_OuvreRoutage = 0;
    LesActions[i].H_OuvreForce = 0;
  }
  DateJourneeCumulsOuverture = date;
  LireCumulsOuverture(date);
  DerniereTentativeCumulsOuvertureMillis = maintenant;
  EnregistrerCumulsOuverture();
}

void EcritureEnROM() {
  if (ModePara == 0) {
    MQTTRepet = 0;
    subMQTT = 0;
  }

  Calibration();
  RecordFichierParametres();  //Nouveau stockage depuis V17
}
void Calibration() {
  kV = KV * float(CalibU) / 1000.0;  //Calibration coefficient to be applied
  kI = KI * float(CalibI) / 1000.0;
}

void init_puissance() {
  PuissanceS_T = 0;
  PuissanceS_M = 0;
  PuissanceI_T = 0;
  PuissanceI_M = 0;  //Puissance Watt affichée en entiers Maison et Triac
  PVAS_T = 0;
  PVAS_M = 0;
  PVAI_T = 0;
  PVAI_M = 0;  //Puissance VA affichée en entiers Maison et Triac
  PuissanceS_T_inst = 0.0;
  PuissanceS_M_inst = 0.0;
  PuissanceI_T_inst = 0.0;
  PuissanceI_M_inst = 0.0;
  PVAS_T_inst = 0.0;
  PVAS_M_inst = 0.0;
  PVAI_T_inst = 0.0;
  PVAI_M_inst = 0.0;
  Puissance_T_moy = 0.0;
  Puissance_M_moy = 0.0;
  PVA_T_moy = 0.0;
  PVA_M_moy = 0.0;
}
void filtre_puissance() {  //Filtre RC

  float A = 0.3;  //Coef pour un lissage en multi-sinus et train de sinus sur les mesures de puissance courte
  float B = 0.7;
  if (!LissageLong) {
    A = 1;
    B = 0;
  }

  Puissance_T_moy = A * (PuissanceS_T_inst - PuissanceI_T_inst) + B * Puissance_T_moy;
  if (Puissance_T_moy < 0) {
    PuissanceI_T = -int(Puissance_T_moy);  //Puissance Watt affichée en entier  Triac
    PuissanceS_T = 0;
  } else {
    PuissanceS_T = int(Puissance_T_moy);
    PuissanceI_T = 0;
  }



  Puissance_M_moy = A * (PuissanceS_M_inst - PuissanceI_M_inst) + B * Puissance_M_moy;
  if (Puissance_M_moy < 0) {
    PuissanceI_M = -int(Puissance_M_moy);  //Puissance Watt affichée en entier Maison
    PuissanceS_M = 0;
  } else {
    PuissanceS_M = int(Puissance_M_moy);
    PuissanceI_M = 0;
  }


  PVA_T_moy = A * (PVAS_T_inst - PVAI_T_inst) + B * PVA_T_moy;  //Puissance VA affichée en entiers
  if (PVA_T_moy < 0) {
    PVAI_T = -int(PVA_T_moy);
    PVAS_T = 0;
  } else {
    PVAS_T = int(PVA_T_moy);
    PVAI_T = 0;
  }

  PVA_M_moy = A * (PVAS_M_inst - PVAI_M_inst) + B * PVA_M_moy;
  if (PVA_M_moy < 0) {
    PVAI_M = -int(PVA_M_moy);
    PVAS_M = 0;
  } else {
    PVAS_M = int(PVA_M_moy);
    PVAI_M = 0;
  }
}

void StockMessage(String m) {
  if (DATE != "") m = DATE + " : " + m;
  MessageH[idxMessage] = m;
  idxMessage = (idxMessage + 1) % 10;
  PrintScroll(m);
}

// *************************************************************
// Stockage parametres en zone SPIFFS (methode 2026 depuis V17)
// *************************************************************
bool RecordFichierParametres() {
  String contenu = SerializeConfiguration();
  File file = LittleFS.open("/parametres.json", FILE_WRITE);
  if (!file) {
    Serial.println("Erreur d'ouverture du fichier paramètres en écriture");
    return false;
  }
  size_t ecrits = file.print(contenu);  //Fichier au format JSON
  file.close();
  if (ecrits != contenu.length()) {
    Serial.println("Erreur d'écriture du fichier paramètres");
    return false;
  }
  Serial.println("Ecriture fichier parametres");
  return true;
}
void ReadFichierParametres() {
  if (!LittleFS.exists("/parametres.json")) {  //Fichier pas encore crée
    RecordFichierParametres();
  }

  File file = LittleFS.open("/parametres.json", "r");
  Serial.println("Lecture du fichier paramètres");
  String content = file.readString();  // lit tout le fichier
  file.close();
  DeserializeConfiguration(content);
}
void StockFichier(String filename, String Contenu) {  //Fichier de données
  File file = LittleFS.open("/" + filename, FILE_WRITE);
  file.print(Contenu);
  file.close();
  Serial.println("Ecriture fichier : " + filename);
}

void RecordEnergieMinuit(String date) {
  JsonDocument conf;

  conf["Date"] = date;

  conf["Energie_M_Soutiree"]     = Energie_M_Soutiree;
  conf["Energie_M_Injectee"]     = Energie_M_Injectee;
  conf["Energie_T_Soutiree"]     = Energie_T_Soutiree;
  conf["Energie_T_Injectee"]     = Energie_T_Injectee;
 
  // Ajout PhDV61 des compteurs totaux UxIx3 d'Energie nette, type 'Linky' en cas de demande reset ou de upload OTA pour ne pas perdre l'encours
  // Ces compteurs servent aussi pour UxI et ils sont en float car les incréments de calcul d'énergie sont petits
  conf["Energie_M_Soutiree_float"] = double(Energie_M_Soutiree);
  conf["Energie_M_Injectee_float"] = double(Energie_M_Injectee);
  conf["EnergieSolaireZendureJourWh"] = EnergieSolaireZendureJourWh;
  conf["EnergieSolaireZendureValide"] = EnergieSolaireZendureValide;
  conf["EnergieBatterieZendureJourWh"] = EnergieBatterieZendureJourWh;
  conf["EnergieBatterieZendureValide"] = EnergieBatterieZendureValide;
  if (date.length() > 0) {
    conf["DateEnergieSolaireZendure"] = date;
  } else {
    conf["DateEnergieSolaireZendure"] = DateEnergieSolaireZendure;
  }

  String Json;
  serializeJson(conf, Json);
  File file = LittleFS.open("/EnergieMinuit.eng", FILE_WRITE);
  file.print(Json);  //Fichier au format JSON
  file.close();
  Serial.println("Ecriture fichier EnergieMinuit.eng");
}

 // Ajout PhDV61 Sauvegarde des compteurs totaux à minuit et Jour en cas de demande reset ou de upload OTA 
 // pour ne pas perdre l'encours. Cette routine est uniquement appelée par reSet() dans CommonFx.ino

void RecordEnergieEncours(String date) { // pour permettre un re-démarrage correct, on stocke les compteurs totaux à minuit et en-cours
  JsonDocument conf;

  conf["Date"] = date;              // On stocke la valeur des compteurs "à minuit", tels qu'ils étaient au changement de jour
                                    // Ainsi, lorsqu'on va lire les valeurs des totaux (Linky ou UxIx2 par exemple), la conso jour sera préservée
                                    // car la référence "minuit" l'a été.
  conf["Energie_M_Soutiree"]     =           EAS_M_J0;  
  conf["Energie_M_Injectee"]     =           EAI_M_J0; 
  conf["Energie_T_Soutiree"]     =           EAS_T_J0;
  conf["Energie_T_Injectee"]     =           EAI_T_J0;

// cas particulier: les totaux ne sont pas sauvegardés par UxIx3 ou UxI. Il faut donc les stocker pour pouvoir les ré-utiliser après Reset.
// Lorsqu'on sait qu'EDF va couper, on peut anticiper en réalisant un reset un peu avant, de manière à préserver au mieux ces compteurs
// Si ce n'est pas possible; on pourra toujours mettre à jour en sauvegardant et rechargeant EnergieMinuit.eng

if ( (Source == "UxIx3") || (Source == "UxI") || (Source == "Zendure") )
// Ajout PhDV61 des compteurs totaux "M" pour ne pas perdre l'encours en cas de demande de reset ou de upload OTA 
{
  conf["Energie_M_Soutiree_float"] = Energie_M_Soutiree_double;
  conf["Energie_M_Injectee_float"] = Energie_M_Injectee_double;
}

 else // Dans les autres cas, les modules stockent les totaux à tout moment 
{    // donc à priori ces deux lignes sont inutiles. Mais on pourra y insérer d'autres cas particuliers... 
  conf["Energie_M_Soutiree_float"] =  (double) Energie_M_Soutiree ; 
  conf["Energie_M_Injectee_float"] =  (double) Energie_M_Injectee ;
}

  conf["EnergieSolaireZendureJourWh"] = EnergieSolaireZendureJourWh;
  conf["EnergieSolaireZendureValide"] = EnergieSolaireZendureValide;
  conf["EnergieBatterieZendureJourWh"] = EnergieBatterieZendureJourWh;
  conf["EnergieBatterieZendureValide"] = EnergieBatterieZendureValide;
  if (date.length() > 0) {
    conf["DateEnergieSolaireZendure"] = date;
  } else {
    conf["DateEnergieSolaireZendure"] = DateEnergieSolaireZendure;
  }

  String Json;
  serializeJson(conf, Json);

  File file = LittleFS.open("/EnergieMinuit.eng", FILE_WRITE);
  file.print(Json);  //Fichier au format JSON
  file.close();
  Serial.println("Ecriture fichier EnergieMinuit.eng");
}

void LectureConsoMatinJour(void) {

  // --->>> Modification PhDV61
  // Attention cette routine est appelée aussi dans le Setup. A ce stade, toutes les variables sont encore à zéro !
  // donc après Reset,  Energie_M_Soutiree = 0 ... etc  En revanche, les valeurs relues de EnergieMinuit.eng ne le sont pas forcément... 

  Energie_Jour_JSY_Soutiree   = 0.0;  
  Energie_Jour_JSY_Injectee   = 0.0;  
  Energie_Minuit_JSY_Soutiree = 0.0; // Cette mise à zéro forcera la mise à jour de ce compteur depuis le JSY MK333 dans le module de lecture UxIx3
  Energie_Minuit_JSY_Injectee = 0.0; // Cette mise à zéro forcera la mise à jour de ce compteur dans le module de lecture UxIx3

  if (!LittleFS.exists("/EnergieMinuit.eng")) {  //Fichier pas encore créé
    RecordEnergieMinuit(DateAMJ);
  }

  File file = LittleFS.open("/EnergieMinuit.eng", "r");  //Fichier energie de la veille, ou d'avant le reset demandé
  Serial.println("Lecture du fichier /EnergieMinuit.eng");
  String json = file.readString();  // lit tout le fichier
  file.close();
  Serial.print("Json Energie reçu:");
  Serial.println(json);
 
  JsonDocument conf;
  DeserializationError error = deserializeJson(conf, json);

  if (error) {
    Serial.print("Erreur de parsing des paramètres: ");
    Serial.println(error.c_str());
    return;
  }

  EnergieSolaireZendureJourWh = conf["EnergieSolaireZendureJourWh"] | 0.0;
  EnergieSolaireZendureValide = conf["EnergieSolaireZendureValide"] | false;
  EnergieBatterieZendureJourWh = conf["EnergieBatterieZendureJourWh"] | 0.0;
  EnergieBatterieZendureValide = conf["EnergieBatterieZendureValide"] | false;
  DateEnergieSolaireZendure =
      String(conf["DateEnergieSolaireZendure"] | "");

  // lecture des compteurs à minuit, qui servent de référence pour calculer les soutirage et injection jour
  EAS_T_J0 = conf["Energie_T_Soutiree"];  //Triac
  EAI_T_J0 = conf["Energie_T_Injectee"];
  EAS_M_J0 = conf["Energie_M_Soutiree"];  //Maison
  EAI_M_J0 = conf["Energie_M_Injectee"];
 
  // --->>> Modification PhDV61 // lecture des compteurs float des totaux d'énergie soutirée et injectée si nécessaire
  if (Source == "UxIx3")    
  {
    Energie_M_Soutiree_double = conf["Energie_M_Soutiree_float"];  // Ce compteur reprend la valeur courante sauvegardée au moment du Reset 
    Energie_M_Injectee_double = conf["Energie_M_Injectee_float"];  // Ce compteur reprend la valeur courante sauvegardée au moment du Reset 
  } 
  else if (Source == "UxI")  
  {
     EASfloat = conf["Energie_M_Soutiree_float"]; 
     EAIfloat = conf["Energie_M_Injectee_float"];
  }
  else if (Source == "Zendure")
  {
     EASfloat = conf["Energie_M_Soutiree_float"];  // Zendure 3CT intègre l'énergie logiciellement, comme UxI
     EAIfloat = conf["Energie_M_Injectee_float"];
  }

  if (Energie_T_Soutiree < EAS_T_J0) {
    Energie_T_Soutiree = EAS_T_J0;
  }
  if (Energie_T_Injectee < EAI_T_J0) {
    Energie_T_Injectee = EAI_T_J0;
  }
  if (Energie_M_Soutiree < EAS_M_J0) {
    Energie_M_Soutiree = EAS_M_J0; 
  }
  if (Energie_M_Injectee < EAI_M_J0) {
    Energie_M_Injectee = EAI_M_J0;
  }
}

void RAZ_Histo_Conso() {
  Energie_T_Soutiree = 0;
  Energie_T_Injectee = 0;
  Energie_M_Soutiree = 0;
  Energie_M_Injectee = 0;
  EnergieSolaireZendureJourWh = 0.0;
  EnergieSolaireZendureValide = false;
  EnergieBatterieZendureJourWh = 0.0;
  EnergieBatterieZendureValide = false;
  ReinitialiserIntegrationZendureBatterie();
  DateEnergieSolaireZendure = DateAMJ;
  RecordEnergieMinuit("");
}
//Importation des paramètres
//***************************
void ImportParametres(String Conf) {
  DeserializeConfiguration(Conf);
  EcritureEnROM();
}
void DeserializeConfiguration(String json) {

  int16_t Hdeb;
  Serial.println("Configuration reçue");
  JsonDocument conf;
  DeserializationError error = deserializeJson(conf, json);

  if (error) {
    Serial.print("Erreur de parsing des paramètres: ");
    Serial.println(error.c_str());
    return;
  }

  String V = Version;

  int Versioncompile = round(100 * V.toFloat());
  int VersionStocke = conf["VersionStocke"];
  ssid = conf["ssid"].as<String>();
  password = conf["password"].as<String>();
  dhcpOn = conf["dhcpOn"];
  Gateway = conf["Gateway"];
  masque = conf["masque"];
  dns = conf["dns"];
  hostname = conf["hostname"] | hostname;
  RMS_IP[0] = conf["IP_Fixe"];
  CleAccesRef = conf["CleAccesRef"] | CleAccesRef;
  hostname = conf["hostname"] | hostname;
  Couleurs = conf["Couleurs"] | Couleurs;
  if (Couleurs.length() == 0) Couleurs = String(CouleurDefaut);
  ModePara = conf["ModePara"];
  ModeReseau = conf["ModeReseau"];
  Horloge = conf["Horloge"];
  idxFuseau = conf["idxFuseau"].isNull() ? idxFuseau : conf["idxFuseau"];
  ntpServer = conf["ntpServer"] | ntpServer;
  ESP32_Type = conf["ESP32_Type"];
  LEDgroupe = conf["LEDgroupe"];
  rotation = conf["rotation"];
  DurEcran = conf["DurEcran"];
  clickPresence = conf["clickPresence"].isNull() ? clickPresence : conf["clickPresence"];
  NumPageBoot = conf["NumPageBoot"].isNull() ? NumPageBoot : conf["NumPageBoot"];
  for (int i = 0; i < 8; i++) {
    Calibre[i] = conf["Calibre" + String(i)];
  }
  pUxI = conf["pUxI"];
  pTemp = conf["pTemp"];
  Source = conf["Source"].as<String>();
#ifdef ROUTEUR_BUILD_LIGHT
  if (Source != "Zendure" && Source != "NotDef") {
    StockMessage("Source " + Source + " absente de cette compilation ; source remise à Non définie");
    Source = "NotDef";
  }
#endif
  RMSextIP = conf["RMSextIP"];
  RMSextIPauto = conf["RMSextIPauto"].isNull() ? RMSextIPauto : conf["RMSextIPauto"];
  ZendureBatteryIP = conf["ZendureBatteryIP"];
  ReserveBatterieZendure = conf["ReserveBatterieZendure"] | 0;
  AmorceBatterieZendure = conf["AmorceBatterieZendure"] | 10;
  EnphaseUser = conf["EnphaseUser"].as<String>();
  EnphasePwd = conf["EnphasePwd"].as<String>();
  EnphaseSerial = conf["EnphaseSerial"].as<String>();
  PureControlClientId = conf["PureControlClientId"] | PureControlClientId;
  PureControlClientSecret = conf["PureControlClientSecret"] | PureControlClientSecret;
  PureControlPeriodeMinutes = conf["PureControlPeriodeMinutes"] | PureControlPeriodeMinutes;
  for (int i = 0; i < 4; i++) {
    PureControlCanal[i] = conf["PureControlCanal" + String(i)].isNull()
                              ? PureControlCanal[i]
                              : conf["PureControlCanal" + String(i)].as<int>();
    PureControlId[i] = conf["PureControlId" + String(i)] | PureControlId[i];
  }
  PureControlPelletIP = conf["PureControlPelletIP"] | PureControlPelletIP;
  PureControlPelletId = conf["PureControlPelletId"] | PureControlPelletId;
  PureControlPelletPeriodeMinutes =
    conf["PureControlPelletPeriodeMinutes"] | PureControlPelletPeriodeMinutes;
  MQTTRepet = conf["MQTTRepet"];
  MQTTIP = conf["MQTTIP"];
  MQTTHost = conf["MQTTHost"].as<String>();
  MQTTTLS = conf["MQTTTLS"].isNull() ? MQTTTLS : conf["MQTTTLS"];
  MQTTPort = conf["MQTTPort"];
  MQTTUser = conf["MQTTUser"].as<String>();
  MQTTPwd = conf["MQTTPwd"].as<String>();
  MQTTPrefix = conf["MQTTPrefix"].as<String>();
  MQTTPrefixEtat = conf["MQTTPrefixEtat"].as<String>();
  MQTTdeviceName = conf["MQTTdeviceName"].as<String>();
  TopicP = conf["TopicP"].as<String>();
  subMQTT = conf["subMQTT"];
  nomRouteur = conf["nomRouteur"].as<String>();
  nomSondeFixe = conf["nomSondeFixe"].as<String>();
  nomSfixePpos = conf["nomSfixePpos"] | nomSfixePpos;
  nomSfixePneg = conf["nomSfixePneg"] | nomSfixePneg;
  nomSondeMobile = conf["nomSondeMobile"].as<String>();
  for (int i = 1; i < LES_ROUTEURS_MAX; i++) {
    RMS_IP[i] = conf["RMS_IP" + String(i)];
  }
  for (int c = 0; c < 4; c++) {
    nomTemperature[c] = conf["nomTemperature" + String(c)].as<String>();
    Source_Temp[c] = conf["Source_Temp" + String(c)].as<String>();
    refTempIP[c] = conf["refTempIP" + String(c)];
    TopicT[c] = conf["TopicT" + String(c)].as<String>();
    canalTempExterne[c] = conf["canalTempExterne" + String(c)];
    offsetTemp[c] = conf["offsetTemp" + String(c)];
  }
  CalibU = conf["CalibU"];
  CalibI = conf["CalibI"];
  Calibration();  //pour UxI
  TempoRTEon = conf["TempoRTEon"];
  WifiSleep = conf["WifiSleep"];
  ComSurv = conf["ComSurv"];
  pSerial = conf["pSerial"];
  Serial2V = conf["Serial2V"].isNull() ? Serial2V : conf["Serial2V"];
  pTriac = conf["pTriac"];
  // Zone des actions
  ReacCACSI = conf["ReacCACSI"];
  Fpwm = conf["Fpwm"];
  PuissanceMaxSoutirage = conf["PuissanceMaxSoutirage"] | 0;  //Absent des anciens fichiers de config : 0 = désactivé
  ModeVacances = conf["ModeVacances"] | false;
  DateFinVacances = conf["DateFinVacances"].as<String>();
  if (DateFinVacances == "null") DateFinVacances = "";
  NbActions = conf["NbActions"];
  int iAct = 0;
  JsonArray arr = conf["Actions"];
  for (JsonObject obj : arr) {
    if (iAct >= NbActions) break;  // éviter de dépasser le tableau
    LesActions[iAct].Actif = obj["Actif"];
    LesActions[iAct].Titre = obj["Titre"].as<String>();
    LesActions[iAct].Host = obj["Host"].as<String>();
    LesActions[iAct].Port = obj["Port"];
    LesActions[iAct].OrdreOn = obj["OrdreOn"].as<String>();
    LesActions[iAct].OrdreOff = obj["OrdreOff"].as<String>();
    LesActions[iAct].Repet = obj["Repet"];
    LesActions[iAct].Tempo = obj["Tempo"];

    if (!obj["Reactivite"].isNull()) {  //Ancien nom de variable en V15
      LesActions[iAct].Ki = obj["Reactivite"];
    } else {
      LesActions[iAct].Ki = obj["Ki"];
      LesActions[iAct].Kp = obj["Kp"];
      LesActions[iAct].Kd = obj["Kd"];
      LesActions[iAct].PID = obj["PID"];
    }
    LesActions[iAct].ForceOuvre = !obj["ForceOuvre"].isNull() ? obj["ForceOuvre"] : 100;
    LesActions[iAct].PuissanceNominale = obj["PuissanceNominale"] | 0;
    if (LesActions[iAct].PuissanceNominale < 0) LesActions[iAct].PuissanceNominale = 0;
    LesActions[iAct].TreserveBatt = !obj["TreserveBatt"].isNull() ? obj["TreserveBatt"] : -1600;
    LesActions[iAct].NbPeriode = obj["NbPeriode"];

    Hdeb = 0;
    JsonArray arrP = !obj["Périodes"].isNull() ? obj["Périodes"] : obj["Periodes"];  //Anciens fichiers avec accent à éviter
    byte i = 0;
    for (JsonObject objP : arrP) {
      if (i >= LesActions[iAct].NbPeriode) break;  // éviter de dépasser le tableau
      LesActions[iAct].Type[i] = objP["Type"];
      LesActions[iAct].Hfin[i] = objP["Hfin"];
      LesActions[iAct].Hdeb[i] = Hdeb;
      Hdeb = LesActions[iAct].Hfin[i];
      LesActions[iAct].Vmin[i] = objP["Vmin"];
      LesActions[iAct].Vmax[i] = objP["Vmax"];
      LesActions[iAct].ONouvre[i] = !objP["ONouvre"].isNull() ? objP["ONouvre"] : 100;
      LesActions[iAct].Tinf[i] = objP["Tinf"];
      LesActions[iAct].Tsup[i] = objP["Tsup"];
      LesActions[iAct].TinfForce[i] = !objP["TinfForce"].isNull() ? objP["TinfForce"] : -1600;
      LesActions[iAct].TsupForce[i] = !objP["TsupForce"].isNull() ? objP["TsupForce"] : -1600;
      LesActions[iAct].Hmin[i] = objP["Hmin"];
      LesActions[iAct].Hmax[i] = objP["Hmax"];
      LesActions[iAct].CanalTemp[i] = objP["CanalTemp"] | 0;
      LesActions[iAct].SelAct[i] = objP["SelAct"] | 0;
      LesActions[iAct].Ooff[i] = objP["Ooff"] | 0;
      LesActions[iAct].O_on[i] = objP["O_on"] | 0;
      LesActions[iAct].Tarif[i] = objP["Tarif"] | 0;
      i++;
    }
    iAct++;
  }
  if (Versioncompile != VersionStocke) RecordFichierParametres();  //Mise à jour num version
}

String SerializeConfiguration() {
  JsonDocument conf;

  conf["Routeur"] = "F1ATB";
  String V = Version;
  int VersionStocke = round(100 * V.toFloat());
  conf["VersionStocke"] = VersionStocke;
  conf["ssid"] = ssid;
  conf["password"] = password;
  conf["dhcpOn"] = dhcpOn;
  conf["IP_Fixe"] = RMS_IP[0];
  conf["Gateway"] = Gateway;
  conf["masque"] = masque;
  conf["dns"] = dns;
  conf["hostname"] = hostname;
  conf["CleAccesRef"] = CleAccesRef;
  conf["hostname"] = hostname;
  conf["Couleurs"] = Couleurs;
  conf["ModePara"] = ModePara;
  conf["ModeReseau"] = ModeReseau;
  conf["Horloge"] = Horloge;
  conf["idxFuseau"] = idxFuseau;
  conf["ntpServer"] = ntpServer;
  conf["ESP32_Type"] = ESP32_Type;
  conf["LEDgroupe"] = LEDgroupe;
  conf["rotation"] = rotation;
  conf["DurEcran"] = DurEcran;
  conf["clickPresence"] = clickPresence;
  conf["NumPageBoot"] = NumPageBoot;
  for (int i = 0; i < 8; i++) {
    conf["Calibre" + String(i)] = Calibre[i];
  }
  conf["pUxI"] = pUxI;
  conf["pTemp"] = pTemp;
  conf["Source"] = Source;
  conf["RMSextIP"] = RMSextIP;
  conf["RMSextIPauto"] = RMSextIPauto;
  conf["ZendureBatteryIP"] = ZendureBatteryIP;
  conf["ReserveBatterieZendure"] = ReserveBatterieZendure;
  conf["AmorceBatterieZendure"] = AmorceBatterieZendure;
  conf["EnphaseUser"] = EnphaseUser;
  conf["EnphasePwd"] = EnphasePwd;
  conf["EnphaseSerial"] = EnphaseSerial;
  conf["PureControlClientId"] = PureControlClientId;
  conf["PureControlClientSecret"] = PureControlClientSecret;
  conf["PureControlPeriodeMinutes"] = PureControlPeriodeMinutes;
  for (int i = 0; i < 4; i++) {
    conf["PureControlCanal" + String(i)] = PureControlCanal[i];
    conf["PureControlId" + String(i)] = PureControlId[i];
  }
  conf["PureControlPelletIP"] = PureControlPelletIP;
  conf["PureControlPelletId"] = PureControlPelletId;
  conf["PureControlPelletPeriodeMinutes"] = PureControlPelletPeriodeMinutes;
  if (ModePara == 0) {
    MQTTRepet = 0;
    subMQTT = 0;
  }
  conf["MQTTRepet"] = MQTTRepet;
  conf["MQTTIP"] = MQTTIP;
  conf["MQTTHost"] = MQTTHost;
  conf["MQTTTLS"] = MQTTTLS;
  conf["MQTTPort"] = MQTTPort;
  conf["MQTTUser"] = MQTTUser;
  conf["MQTTPwd"] = MQTTPwd;
  conf["MQTTPrefix"] = MQTTPrefix;
  conf["MQTTPrefixEtat"] = MQTTPrefixEtat;
  conf["MQTTdeviceName"] = MQTTdeviceName;
  conf["TopicP"] = TopicP;
  conf["subMQTT"] = subMQTT;
  conf["nomRouteur"] = nomRouteur;
  conf["nomSondeFixe"] = nomSondeFixe;
  conf["nomSfixePpos"] = nomSfixePpos;
  conf["nomSfixePneg"] = nomSfixePneg;
  conf["nomSondeMobile"] = nomSondeMobile;
  for (int i = 0; i < LES_ROUTEURS_MAX; i++) {
    conf["RMS_IP" + String(i)] = RMS_IP[i];
  }

  for (int c = 0; c < 4; c++) {
    conf["nomTemperature" + String(c)] = nomTemperature[c];
    conf["Source_Temp" + String(c)] = Source_Temp[c];
    conf["refTempIP" + String(c)] = refTempIP[c];
    conf["TopicT" + String(c)] = TopicT[c];
    conf["canalTempExterne" + String(c)] = canalTempExterne[c];
    conf["offsetTemp" + String(c)] = offsetTemp[c];
  }
  conf["CalibU"] = CalibU;
  conf["CalibI"] = CalibI;
  conf["TempoRTEon"] = TempoRTEon;
  conf["WifiSleep"] = WifiSleep;
  conf["ComSurv"] = ComSurv;
  conf["pSerial"] = pSerial;
  conf["Serial2V"] = Serial2V;
  conf["pTriac"] = pTriac;
  // Enregistrement des Actions
  if (ReacCACSI < 1)
    ReacCACSI = 1;
  if (Fpwm < 5)
    Fpwm = 500;
  conf["ReacCACSI"] = ReacCACSI;
  conf["Fpwm"] = Fpwm;
  if (PuissanceMaxSoutirage < 0)
    PuissanceMaxSoutirage = 0;
  conf["PuissanceMaxSoutirage"] = PuissanceMaxSoutirage;
  conf["ModeVacances"] = ModeVacances;
  conf["DateFinVacances"] = DateFinVacances;
  conf["NbActions"] = NbActions;
  JsonArray arr = conf["Actions"].to<JsonArray>();
  for (int iAct = 0; iAct < NbActions; iAct++) {

    JsonObject obj = arr.add<JsonObject>();
    obj["Action"] = iAct;
    obj["Actif"] = LesActions[iAct].Actif;
    obj["Titre"] = LesActions[iAct].Titre;
    obj["Host"] = LesActions[iAct].Host;
    obj["Port"] = LesActions[iAct].Port;
    obj["OrdreOn"] = LesActions[iAct].OrdreOn;
    obj["OrdreOff"] = LesActions[iAct].OrdreOff;
    obj["ForceOuvre"] = LesActions[iAct].ForceOuvre;
    obj["PuissanceNominale"] = LesActions[iAct].PuissanceNominale;
    obj["TreserveBatt"] = LesActions[iAct].TreserveBatt;
    obj["Repet"] = LesActions[iAct].Repet;
    obj["Tempo"] = LesActions[iAct].Tempo;
    obj["Kp"] = LesActions[iAct].Kp;
    obj["Ki"] = LesActions[iAct].Ki;
    obj["Kd"] = LesActions[iAct].Kd;
    obj["PID"] = LesActions[iAct].PID;
    obj["NbPeriode"] = LesActions[iAct].NbPeriode;
    //JsonArray arrP = obj["Périodes"].to<JsonArray>();
    JsonArray arrP = obj["Periodes"].to<JsonArray>();
    for (byte i = 0; i < LesActions[iAct].NbPeriode; i++) {
      JsonObject objP = arrP.add<JsonObject>();
      if (ModePara == 0) {  // standard
        LesActions[iAct].CanalTemp[i] = -1;
        LesActions[iAct].SelAct[i] = 255;
      }
      objP["Periode"] = i;
      objP["Type"] = LesActions[iAct].Type[i];
      objP["Hfin"] = LesActions[iAct].Hfin[i];
      objP["Vmin"] = LesActions[iAct].Vmin[i];
      objP["Vmax"] = LesActions[iAct].Vmax[i];
      objP["ONouvre"] = LesActions[iAct].ONouvre[i];
      objP["Tinf"] = LesActions[iAct].Tinf[i];
      objP["Tsup"] = LesActions[iAct].Tsup[i];
      objP["TinfForce"] = LesActions[iAct].TinfForce[i];
      objP["TsupForce"] = LesActions[iAct].TsupForce[i];
      objP["Hmin"] = LesActions[iAct].Hmin[i];
      objP["Hmax"] = LesActions[iAct].Hmax[i];
      objP["CanalTemp"] = LesActions[iAct].CanalTemp[i];
      objP["SelAct"] = LesActions[iAct].SelAct[i];
      objP["Ooff"] = LesActions[iAct].Ooff[i];
      objP["O_on"] = LesActions[iAct].O_on[i];
      objP["Tarif"] = LesActions[iAct].Tarif[i];
    }
  }
  String Json;
  serializeJson(conf, Json);
  return Json;
}

void Record_Data(String dateAMJ, String MesSage, int16_t HeureCouranteDeci_) {
  if (dateAMJ == "") return;
  //Test s'il y a de la place
  int Occupation = 100 * LittleFS.usedBytes() / LittleFS.totalBytes();
  Serial.println("Occupation:" + String(Occupation));
  if (Occupation > 80) {
    int LePlusVieux = 333333;
    int p, dateJ;
    String S = "", FileName;
    File root = LittleFS.open("/");
    File file = root.openNextFile();
    while (file) {
      FileName = String(file.name());
      p = FileName.indexOf(".csv");
      if (p > 6) {
        dateJ = FileName.substring(p - 6, p).toInt();
        if (dateJ < LePlusVieux) {
          LePlusVieux = dateJ;
          S = FileName;
        }
      }
      file = root.openNextFile();
    }
    LittleFS.remove("/" + S);  //On retire le fichier du mois le plus vieux
  }
  String AM_file = "/Mois_Wh_" + dateAMJ.substring(0, 6) + ".csv";
  bool biSonde = false;
  if (nomSondeFixe != "" && (Source_data == "UxIx2" || ((Source_data == "ShellyEm" || Source_data == "ShellyPro") && EnphaseSerial.toInt() != 3))) biSonde = true;

  String New_Record_Conf = "Date";

  String Data = dateAMJ + "," + String(EnergieJour_M_Soutiree) + "," + String(EnergieJour_M_Injectee);

  if (EnergieJour_M_Soutiree > 1000000 || EnergieJour_M_Injectee > 1000000) Data = dateAMJ + ", ,";  //Aberration à certains ReseT
  New_Record_Conf += "," + Filtre_Nom(nomSondeMobile) + " / Soutiree," + Filtre_Nom(nomSondeMobile) + " / Injectee";
  if (nomSondeFixe != "" && nomSfixePpos != "" && biSonde && EnergieJour_T_Soutiree < 1000000) {
    New_Record_Conf += "," + Filtre_Nom(nomSondeFixe) + " / " + Filtre_Nom(nomSfixePpos);
    Data += "," + String(EnergieJour_T_Soutiree);
  } else {
    New_Record_Conf += ",";  //Colonne vide
    Data += ",";
  }
  if (nomSondeFixe != "" && nomSfixePneg != "" && biSonde && EnergieJour_T_Injectee < 1000000) {
    New_Record_Conf += "," + Filtre_Nom(nomSondeFixe) + " / " + Filtre_Nom(nomSfixePneg);
    Data += "," + String(EnergieJour_T_Injectee);
  } else {
    New_Record_Conf += ",";  //Colonne vide
    Data += ",";
  }
  New_Record_Conf += ",Conso solaire (Wh),Production solaire (Wh)";
  unsigned long energieBatterieWh;
  String energieBatterieCSV = "";
  if (EnergieBatterieZendureValide &&
      ZendureSolaire::ArrondirEnergieWh(EnergieBatterieZendureJourWh,
                                        energieBatterieWh)) {
    energieBatterieCSV = String(energieBatterieWh);
  }
  Data += "," + energieBatterieCSV;
  unsigned long energieProductionSolaireWh;
  String productionSolaireCSV = "";
  if (EnergieSolaireZendureValide &&
      ZendureSolaire::ArrondirEnergieWh(EnergieSolaireZendureJourWh,
                                        energieProductionSolaireWh)) {
    productionSolaireCSV = String(energieProductionSolaireWh);
  }
  Data += "," + productionSolaireCSV;
  New_Record_Conf += ",Pellets consommes (kg),Heure Deci. ,Message,Wh Routage actions 0+1,Wh Force actions 0+1,Compteur pellets (PQT)";
  String ConsommationPelletsCSV = "";
  String CompteurPelletsCSV = "";
  bool nouveauRelevePelletsValide = false;
  ActualiserConsommationPellets(dateAMJ, ConsommationPelletsCSV, CompteurPelletsCSV,
                                nouveauRelevePelletsValide, New_Record_Conf);
  float Duree = float(HeureCouranteDeci_) / 100.0;
  Data += "," + ConsommationPelletsCSV + "," + String(Duree) + "," + SansAccentsCSV(MesSage) +
          "," + EnergieCumuleeActionsCSV(true) + "," +
          EnergieCumuleeActionsCSV(false) + "," + CompteurPelletsCSV;
  if (!LittleFS.exists(AM_file)) {
    File file = LittleFS.open(AM_file, FILE_WRITE);
    if (!file) {
      Serial.println("Erreur d'ouverture du fichier mensuel en écriture");
      StockMessage("Erreur d'écriture de l'historique mensuel");
      return;
    }
    String entete = New_Record_Conf + "\r\n";
    size_t ecrits = file.print(entete);
    file.close();
    if (ecrits != entete.length()) {
      Serial.println("Erreur d'écriture de l'en-tête mensuel");
      StockMessage("Erreur d'écriture de l'historique mensuel");
      return;
    }
    Record_Conf = New_Record_Conf;
  } else if (New_Record_Conf != Record_Conf) {
    File fileJ = LittleFS.open(AM_file, FILE_APPEND);
    if (!fileJ) {
      Serial.println("Erreur d'ouverture du fichier mensuel pour l'en-tête");
      StockMessage("Erreur d'écriture de l'historique mensuel");
      return;
    }
    String entete = New_Record_Conf + "\r\n";
    size_t ecrits = fileJ.print(entete);
    fileJ.close();
    if (ecrits != entete.length()) {
      Serial.println("Erreur d'écriture de la nouvelle configuration CSV");
      StockMessage("Erreur d'écriture de l'historique mensuel");
      return;
    }
    Record_Conf = New_Record_Conf;
  }
  File fileJ = LittleFS.open(AM_file, FILE_APPEND);
  if (!fileJ) {
    Serial.println("Erreur d'ouverture du fichier mensuel pour la ligne");
    StockMessage("Erreur d'écriture de l'historique mensuel");
    return;
  }
  String ligne = Data + "\r\n";
  size_t ecrits = fileJ.print(ligne);
  fileJ.close();
  if (ecrits != ligne.length()) {
    Serial.println("Erreur d'écriture de la ligne CSV");
    StockMessage("Erreur d'écriture de l'historique mensuel");
    return;
  }

  if (nouveauRelevePelletsValide &&
      DateHistoriquePelletsValide(DateAMJ) &&
      DateAMJ != dateAMJ &&
      EtatPellets.dateCumulJour == dateAMJ) {
    EtatHistoriquePellets prochainEtat = EtatPellets;
    prochainEtat.cumulJour = 0;
    prochainEtat.dateCumulJour = DateAMJ;
    prochainEtat.cumulJourValide = false;
    if (EnregistrerEtatHistoriquePellets(prochainEtat.dernierTotal,
                                         prochainEtat.dateDerniereReference,
                                         prochainEtat.cumulJour,
                                         prochainEtat.dateCumulJour,
                                         prochainEtat.cumulJourValide)) {
      EtatPellets = prochainEtat;
    }
  }
}
String SansAccentsCSV(String texte) {
  texte.replace("À", "A");
  texte.replace("Á", "A");
  texte.replace("Â", "A");
  texte.replace("Ã", "A");
  texte.replace("Ä", "A");
  texte.replace("Å", "A");
  texte.replace("Æ", "AE");
  texte.replace("Ç", "C");
  texte.replace("È", "E");
  texte.replace("É", "E");
  texte.replace("Ê", "E");
  texte.replace("Ë", "E");
  texte.replace("Ì", "I");
  texte.replace("Í", "I");
  texte.replace("Î", "I");
  texte.replace("Ï", "I");
  texte.replace("Ð", "D");
  texte.replace("Ñ", "N");
  texte.replace("Ò", "O");
  texte.replace("Ó", "O");
  texte.replace("Ô", "O");
  texte.replace("Õ", "O");
  texte.replace("Ö", "O");
  texte.replace("Ø", "O");
  texte.replace("Ù", "U");
  texte.replace("Ú", "U");
  texte.replace("Û", "U");
  texte.replace("Ü", "U");
  texte.replace("Ý", "Y");
  texte.replace("Þ", "TH");
  texte.replace("ß", "ss");
  texte.replace("à", "a");
  texte.replace("á", "a");
  texte.replace("â", "a");
  texte.replace("ã", "a");
  texte.replace("ä", "a");
  texte.replace("å", "a");
  texte.replace("æ", "ae");
  texte.replace("ç", "c");
  texte.replace("è", "e");
  texte.replace("é", "e");
  texte.replace("ê", "e");
  texte.replace("ë", "e");
  texte.replace("ì", "i");
  texte.replace("í", "i");
  texte.replace("î", "i");
  texte.replace("ï", "i");
  texte.replace("ð", "d");
  texte.replace("ñ", "n");
  texte.replace("ò", "o");
  texte.replace("ó", "o");
  texte.replace("ô", "o");
  texte.replace("õ", "o");
  texte.replace("ö", "o");
  texte.replace("ø", "o");
  texte.replace("ù", "u");
  texte.replace("ú", "u");
  texte.replace("û", "u");
  texte.replace("ü", "u");
  texte.replace("ý", "y");
  texte.replace("ÿ", "y");
  texte.replace("Œ", "OE");
  texte.replace("œ", "oe");
  texte.replace("’", "'");
  texte.replace("–", "-");
  texte.replace("—", "-");
  texte.replace("…", "...");
  return texte;
}

String Filtre_Nom(String Nom) {
  Nom = SansAccentsCSV(Nom);
  Nom.replace(",", ".");
  Nom.replace("#", "=");
  return Nom;
}

String EnergieCumuleeActionsCSV(bool enRoutage) {
  if (NbActions < 2 || NbActions > LES_ACTIONS_LENGTH) return "";

  double energieWh = 0.0;
  for (int i = 0; i < 2; i++) {
    double heures = enRoutage ? LesActions[i].H_OuvreRoutage
                              : LesActions[i].H_OuvreForce;
    int puissance = LesActions[i].PuissanceNominale;
    if (!isfinite(heures) || heures < 0 ||
        (heures > 0 && puissance <= 0)) {
      return "";
    }
    energieWh += static_cast<double>(puissance) * heures;
  }

  if (!isfinite(energieWh) || energieWh < 0 ||
      energieWh > static_cast<double>(ULONG_MAX) - 0.5) {
    return "";
  }
  return String(static_cast<unsigned long>(energieWh + 0.5));
}

void LitLastRecord_Conf() {  // Lire la dernière configuration connue

  String ligne = "";
  LastRecordConf = true;
  String AM_file = "/Mois_Wh_" + DateAMJ.substring(0, 6) + ".csv";

  if (LittleFS.exists(AM_file)) {
    File file = LittleFS.open(AM_file);
    while (file.available()) {
      char c = file.read();
      if (c == '\n' || c == '\r') {
        if (ligne.length() > 10) {
          if (ligne.indexOf("Date,") == 0) {
            ligne.trim();
            Record_Conf = ligne;
          }
          ligne = "";
        }
      } else {
        ligne += String(c);
      }
    }
    file.close();
  } else {
    Record_Conf = "";
  }
}
