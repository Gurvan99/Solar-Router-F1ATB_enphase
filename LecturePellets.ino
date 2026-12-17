#include <HTTPClient.h>
#include <WiFi.h>
#include <ArduinoJson.h>
#include <math.h>
#include <stdlib.h>

bool LireTotalPellets(const String &ip, double &total) {
  DIAGNOSTIC_CHRONO(Pellets);
  IPAddress adresse;
  if (!adresse.fromString(ip)) {
    Serial.println("Pellets : adresse IP invalide.");
    return false;
  }

  HTTPClient requete;
  requete.setConnectTimeout(5000);
  requete.setTimeout(10000);
  const String url = "http://" + ip + "/cgi-bin/sendmsg.lua?cmd=GET%20ALLS";
  if (!requete.begin(url)) {
    Serial.println("Pellets : initialisation HTTP impossible.");
    return false;
  }
  requete.setReuse(false);
  const int codeHTTP = requete.GET();
  if (codeHTTP != 200) {
    Serial.println("Pellets : échec de lecture HTTP " + String(codeHTTP));
    requete.end();
    return false;
  }

  const String reponse = requete.getString();
  requete.end();

  JsonDocument document;
  const DeserializationError erreur = deserializeJson(document, reponse);
  if (erreur) {
    Serial.println("Pellets : réponse JSON invalide : " + String(erreur.c_str()));
    return false;
  }

  JsonVariantConst donnees = document["DATA"];
  if (donnees.isNull()) {
    Serial.println("Pellets : objet DATA absent de la réponse.");
    return false;
  }

  JsonVariantConst valeurPQT = donnees["PQT"];
  if (valeurPQT.isNull()) {
    Serial.println("Pellets : clé PQT absente de la réponse.");
    return false;
  }

  if (valeurPQT.is<const char *>()) {
    const char *texte = valeurPQT.as<const char *>();
    char *fin = nullptr;
    total = strtod(texte, &fin);
    if (fin == texte || *fin != '\0') {
      Serial.println("Pellets : valeur PQT non numérique.");
      return false;
    }
  } else if (valeurPQT.is<double>()) {
    total = valeurPQT.as<double>();
  } else {
    Serial.println("Pellets : valeur PQT non numérique.");
    return false;
  }

  if (!isfinite(total) || total < 0) {
    Serial.println("Pellets : valeur PQT hors limites.");
    return false;
  }
  return true;
}
