// ***************
// *  WEB SERVER *
// ***************
#include <Arduino.h>
bool opened = false;
String ConfImport;
void Init_Server() {
  // Init Web Server on port 80
#ifdef ROUTEUR_DIAGNOSTIC_WEB
  server.on("/ajax_diagnostic", HTTP_GET, handleDiagnostic);
  WiFi.onEvent([](WiFiEvent_t evenement) {
    if (evenement == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
      DIAGNOSTIC_ERREUR(WifiDeconnexion);
    }
  });
#endif
  server.on("/", handleRoot);
  server.on("/rapide", handleRapide);
  server.on("/ajax_rapide", handleAjaxRapide);
  server.on("/MainJS1", handleMainJS1);
  server.on("/MainJS2", handleMainJS2);
  server.on("/MainJS3", handleMainJS3);
  server.on("/Para", handlePara);
  server.on("/PureControl", handlePureControl);
  server.on("/PureControlConfig", HTTP_GET, handlePureControlConfig);
  server.on("/PureControlConfig", HTTP_POST, handlePureControlSave);
  server.on("/ParaJS1", handleParaJS1);
  server.on("/ParaJS2", handleParaJS2);
  server.on("/ParaCommunJS", handleParaCommunJS);
  server.on("/ParaFixe", handleParaFixe);  //Paramètres fixes en fichier
  server.on("/ParaVar", handleParaVar);    //Paramètres variables
  server.on("/ParaNew", HTTP_POST, handleParaNew);
  server.on("/CleUpdate", handleCleUpdate);
  server.on("/Actions", handleActions);
  server.on("/ActionsJS1", handleActionsJS1);
  server.on("/ActionsJS2", handleActionsJS2);
  server.on("/ActionsJS3", handleActionsJS3);
  server.on("/ActionsJS4", handleActionsJS4);
  server.on("/PinsActionsJS", handlePinsActionsJS);
  server.on("/ShowAction", handleShowAction);
  server.on("/UpdateK", handleUpdateK);
  server.on("/Brute", handleBrute);
  server.on("/BruteJS1", handleBruteJS1);
  server.on("/BruteJS2", handleBruteJS2);
#ifndef ROUTEUR_NO_HISTOGRAMMES
  server.on("/ajax_histo48h", handleAjaxHisto48h);
#endif
  server.on("/ajax_histo1an", handleAjaxHisto1an);
  server.on("/ajax_dataRMS", handleAjaxRMS);
  server.on("/ajax_dataESP32", handleAjaxESP32);
  server.on("/ajax_debugRoutage", handleAjaxDebugRoutage);
  server.on("/ajax_data", handleAjaxData);
#ifndef ROUTEUR_NO_HISTOGRAMMES
  server.on("/ajax_data10mn", handleAjaxData10mn);
#endif
  server.on("/ajax_etatActions", handleAjax_etatActions);
  server.on("/ajax_etatActionX", handleAjax_etatActionX);
  server.on("/ForceAction", handleForceAction);
  server.on("/ajax_Temperature", handleAjaxTemperature);
  server.on("/ajax_Noms", handleAjaxNoms);
  server.on("/ajaxRAZhisto", handleajaxRAZhisto);
  server.on("/SetGPIO", handleSetGpio);
  server.on("/Export", handleExport);
  server.on("/export_file", handleExport_file);
  server.on("/ListeFile", handleListeFile);
  server.on("/restart", handleRestart);
  server.on("/Wifi", handleWifi);
  server.on("/AP_ScanWifi", handleAP_ScanWifi);
  server.on("/AP_SetWifi", handleAP_SetWifi);
  server.on("/Heure", handleHeure);
  server.on("/HourUpdate", handleHourUpdate);
  server.on("/Couleurs", handleCouleurs);
  server.on("/CommunCouleurJS", handleCommunCouleurJS);
  server.on("/CouleursAjax", handleCouleursAjax);
  server.on("/CouleurUpdate", handleCouleurUpdate);
  server.on("/commun.css", handleCommunCSS);
  server.on("/favicon.ico", handleFavicon);
  server.on("/favicon192.ico", handleFavicon192);
  server.on("/manifest.json", handleManifest);
  server.onNotFound(handleNotFound);

  // SERVER OTA

  server.on("/OTA", HTTP_GET, []() {
    lectureCookie(OtaHtml);
  });

  /*handling uploading firmware file */
  server.on(
    "/update", HTTP_POST, []() {
      server.send(200, "text/plain", (Update.hasError()) ? "FAIL" : "OK");
      ReseT((Update.hasError()) ? "Update FAIL" : "Update OK");
    },
    []() {
      HTTPUpload &upload = server.upload();
      if (upload.status == UPLOAD_FILE_START) {
        TelnetPrintln("Update: " + String(upload.filename));
        if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {  // start with max available size
          Update.printError(Serial);
        }
      } else if (upload.status == UPLOAD_FILE_WRITE) {
        /* flashing firmware to ESP*/
        if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
          Update.printError(Serial);
        }
      } else if (upload.status == UPLOAD_FILE_END) {
        if (Update.end(true)) {  // true to set the size to the current progress
          TelnetPrintln("Update Success: Rebooting..." + String(upload.totalSize));
        } else {
          Update.printError(Serial);
        }
      }
    });

  /*handling uploading file */
  server.on(
    "/import", HTTP_POST, []() {
      server.send(200, "text/plain", "OK");
    },
    []() {
      HTTPUpload &upload = server.upload();

      // La variable pour stocker le nom du fichier (si elle est globale ou statique)
      static String fileName;

      if (upload.status == UPLOAD_FILE_START)  // État de début du téléversement
      {
        // --- C'EST ICI QUE VOUS RÉCUPÉREZ LE NOM DU FICHIER ---
        fileName = upload.filename;

        TelnetPrintln("Début Upload du fichier: " + fileName);
        ConfImport = "";

        // Votre logique existante (ici, pour `opened`)
        if (opened == false) {
          opened = true;
        }
      } else if (upload.status == UPLOAD_FILE_WRITE) {
        for (int i = 0; i < upload.currentSize; i++) {
          ConfImport += String(char(upload.buf[i]));
        }
      } else if (upload.status == UPLOAD_FILE_END) {
        TelnetPrintln("Fin Upload du fichier: " + fileName);
        if (fileName.indexOf(".json") > 0) 
        {
          int nbOK = 0;
          if (ConfImport.indexOf("Version") != -1)
            nbOK += 1;
          if (ConfImport.indexOf("Couleurs") != -1)
            nbOK += 1;
          if (ConfImport.indexOf("Source") != -1)
            nbOK += 1;
          if (ConfImport.indexOf("NbActions") != -1)
            nbOK += 1;
          if (nbOK == 4) ImportParametres(ConfImport);
            //C'est un fichier de paramètres de configuration
        }
        else if (fileName.indexOf("EnergieMinuit.eng") != -1) 
          { 
            StockFichier(fileName, ConfImport);  
            // et relecture,car un reset ou téléchargement OTA entraine une sauvegarde des paramètres et écraserait ce qu'on vient d'écrire ...
            LectureConsoMatinJour(); // PhDV61 pour repartir avec les valeurs maintenant stockées dans "EnergieMinuit.eng" 
          }
          else StockFichier(fileName, ConfImport); 
      }
    });

  // here the list of headers to be recorded
  const char *headerkeys[] = { "User-Agent", "Cookie" };
  size_t headerkeyssize = sizeof(headerkeys) / sizeof(char *);
  // ask server to track these headers
  server.collectHeaders(headerkeys, headerkeyssize);

  server.begin();
}

void handleRoot() {  // Pages principales
  DIAGNOSTIC_CHRONO(Html);

  server.send(200, "text/html", MainHtml);
}
void handleRapide() {
  DIAGNOSTIC_CHRONO(Html);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/html", PageRapide);
}
void handleAjaxRapide() {
  DIAGNOSTIC_CHRONO(AjaxRapide);
  JsonDocument doc;
  const bool compteurSecondaire = nomSondeFixe != "" &&
      (Source_data == "UxIx2" ||
       ((Source_data == "ShellyEm" || Source_data == "ShellyPro") && EnphaseSerial.toInt() != 3));

  doc["date"] = DATE;
  doc["soutiree"] = EnergieJour_M_Soutiree;
  doc["injectee"] = EnergieJour_M_Injectee;
  doc["zendure"] = Source_data == "Zendure";
  if (Source_data == "Zendure") {
    if (ZendurePowerValide) {
      doc["PowerSecteur"] = PowerSecteur;
    } else {
      doc["PowerSecteur"] = nullptr;
    }
    if (ZendurePuissanceBatterieValide) {
      doc["PwBattery"] = PwBattery;
    } else {
      doc["PwBattery"] = nullptr;
    }
    if (PwBatteryCharge >= 0) {
      doc["PwBatteryCharge"] = PwBatteryCharge;
    } else {
      doc["PwBatteryCharge"] = nullptr;
    }
    if (BatteryStatus >= 0) {
      doc["BatteryStatus"] = BatteryStatus;
    } else {
      doc["BatteryStatus"] = nullptr;
    }
    if (EnergieSolaireZendureValide) {
      doc["EnergieSolaireZendureJourWh"] = EnergieSolaireZendureJourWh;
    } else {
      doc["EnergieSolaireZendureJourWh"] = nullptr;
    }
  }
  doc["secondaire"] = compteurSecondaire;
  if (compteurSecondaire) {
    doc["soutireeSecondaire"] = EnergieJour_T_Soutiree;
    doc["injecteeSecondaire"] = EnergieJour_T_Injectee;
  }

  JsonArray temperaturesJson = doc["temperatures"].to<JsonArray>();
  for (int canal = 0; canal < 4; canal++) {
    if (Source_Temp[canal] == "tempNo") continue;
    JsonObject mesure = temperaturesJson.add<JsonObject>();
    mesure["nom"] = nomTemperature[canal];
    if (TemperatureValide[canal] > 0 && temperature[canal] > -100) {
      mesure["valeur"] = temperature[canal];
    } else {
      mesure["valeur"] = nullptr;
    }
  }

  JsonArray actionsJson = doc["actions"].to<JsonArray>();
  for (int i = 0; i < NbActions; i++) {
    if (LesActions[i].Actif <= 0 || (ITmode == 0 && i == 0)) continue;

    JsonObject action = actionsJson.add<JsonObject>();
    const bool commandeOnOff = LesActions[i].Actif == 1 && i > 0;
    action["id"] = i;
    action["nom"] = LesActions[i].Titre;
    action["etat"] = commandeOnOff
        ? (LesActions[i].On ? "On" : "Off")
        : "Ouverture";
    const int ouverture = commandeOnOff
        ? (LesActions[i].On ? 100 : 0)
        : 100 - Retard[i];
    action["ouverture"] = ouverture;
    if (LesActions[i].PuissanceNominale > 0) {
      action["puissanceEstimee"] = static_cast<unsigned long>(
          LesActions[i].PuissanceNominale * (ouverture / 100.0f) + 0.5f);
    } else {
      action["puissanceEstimee"] = nullptr;
    }
    action["forcage"] = LesActions[i].tOnOff;
    action["routageHeures"] = int(LesActions[i].H_OuvreRoutage * 100.0);
    action["routageWh"] = static_cast<unsigned long>(
        LesActions[i].PuissanceNominale * LesActions[i].H_OuvreRoutage + 0.5f);
    action["forceHeures"] = int(LesActions[i].H_OuvreForce * 100.0);
    action["forceWh"] = static_cast<unsigned long>(
        LesActions[i].PuissanceNominale * LesActions[i].H_OuvreForce + 0.5f);
  }

  String reponse;
  serializeJson(doc, reponse);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", reponse);
}
void handleWifi() {
  lectureCookie(ConnectAP_Html);
}
void handleMainJS1() {                  // Code Javascript
  String S = "var biSonde=false;\r\n";  // Pour tracer immediatement tableau Mesures
  if (nomSondeFixe != "" && (Source_data == "UxIx2" || ((Source_data == "ShellyEm" || Source_data == "ShellyPro") && EnphaseSerial.toInt() != 3))) {
    S = "var biSonde=true;\r\n";
  }
  server.setContentLength(S.length() + strlen(MainJS1)); // on evite de pré-concaténer S + MainJS1 pour ne pas saturer la RAM
  server.send(200, "text/javascript", S);
  server.sendContent(MainJS1, strlen(MainJS1)); // sendContent : streame sans alloc heap
}
void handleMainJS2() {  // Code Javascript
  CacheEtClose(300);
  SendGzipJS(MainJS2_gz, MainJS2_gz_len);
}
void handleMainJS3() {  // Code Javascript
  CacheEtClose(300);
  SendGzipJS(MainJS3_gz, MainJS3_gz_len);
}
void handleBrute() {  // Page données brutes
  CacheEtClose(300);
  server.send_P(200, "text/html", PageBrute); // send_P : streame sans alloc heap
}
void handleBruteJS1() {  // Code Javascript
  CacheEtClose(300);
  SendGzipJS(PageBruteJS1_gz, PageBruteJS1_gz_len);
}
void handleBruteJS2() {  // Code Javascript
  CacheEtClose(300);
  SendGzipJS(PageBruteJS2_gz, PageBruteJS2_gz_len);
}
void handleAjaxRMS() {  // Envoi des dernières données  brutes reçues du RMS
  String S = "";
  String RMSExtDataB = "";
  int LastIdx = server.arg(0).toInt();
  if (Source == "Ext") {
    // Use WiFiClient class to create TCP connections
    WiFiClient clientESP_RMS;
    String host = IP2String(RMSextIP);
    if (!clientESP_RMS.connect(host.c_str(), 80, 3000)) {
      delay(500);
      if (!clientESP_RMS.connect(host.c_str(), 80, 3000)) {
        StockMessage("connection to ESP_RMS external failed (call from  handleAjaxRMS)");
        clientESP_RMS.stop();
        delay(100);
        return;
      }
    }
    String url = "/ajax_dataRMS?idx=" + String(LastIdx);
    clientESP_RMS.print(String("GET ") + url + " HTTP/1.1\r\n" + "Host: " + host + "\r\n" + "Connection: close\r\n\r\n");
    unsigned long timeout = millis();
    while (clientESP_RMS.available() == 0) {
      if (millis() - timeout > 5000) {
        StockMessage(">>> clientESP_RMS Timeout !");
        clientESP_RMS.stop();
        return;
      }
    }
    // Lecture des données brutes distantes
    while (clientESP_RMS.available()) {
      RMSExtDataB += clientESP_RMS.readStringUntil('\r');
    }
    S = RMSExtDataB.substring(RMSExtDataB.indexOf("\n\n") + 2);
    clientESP_RMS.stop();
  } else {
    S = DATE + RS + Source_data;
    if (Source_data == "NotDef") {
      S += GS + " ";
    }
#ifndef ROUTEUR_BUILD_LIGHT
    if (Source_data == "UxI") {
      S += RS + String(Tension_M) + RS + String(Intensite_M) + RS + String(PowerFactor_M) + GS;
      int i0 = 0;
      int i1 = 0;
      for (int i = 0; i < 100; i++) {
        i1 = (i + 1) % 100;
        if (voltM[i] <= 0 && voltM[i1] > 0) {
          i0 = i1;  // Point de départ tableau . Phase positive
          i = 100;
        }
      }
      for (int i = 0; i < 100; i++) {
        i1 = (i + i0) % 100;
        S += String(int(10 * voltM[i1])) + RS;  // Voltages*10. Increase dynamic
      }
      S += "0" + GS;
      for (int i = 0; i < 100; i++) {
        i1 = (i + i0) % 100;
        S += String(int(10 * ampM[i1])) + RS;  // Currents*10
      }
      S += "0";
    }
    if (Source_data == "UxIx2") {

      S += GS + String(Tension_M) + RS + String(Intensite_M) + RS + String(PuissanceS_M - PuissanceI_M) + RS + String(PowerFactor_M) + RS + String(Energie_M_Soutiree) + RS + String(Energie_M_Injectee);
      S += RS + String(Tension_T) + RS + String(Intensite_T) + RS + String(PuissanceS_T - PuissanceI_T) + RS + String(PowerFactor_T) + RS + String(Energie_T_Soutiree) + RS + String(Energie_T_Injectee);
      S += RS + String(Frequence);
    }
    if (Source_data == "Linky") {
      S += GS;
      while (LastIdx != IdxDataRawLinky) {
        S += String(DataRawLinky[LastIdx]);
        LastIdx = (1 + LastIdx) % 10000;
      }
      S += GS + String(IdxDataRawLinky);
    }
    if (Source_data == "Enphase") {
      S += GS + String(Tension_M) + RS + String(Intensite_M) + RS + String(PuissanceS_M - PuissanceI_M) + RS + String(PowerFactor_M) + RS + String(Energie_M_Soutiree) + RS + String(Energie_M_Injectee);
      S += RS + String(PactProd) + RS + String(PactConso_M);
      String msgTokenEnphase = "Not Received from Enphase";
      if (TokenEnphase.length() > 50) {
        msgTokenEnphase = "Ok Received from Enphase";
      }
      String msgEnvoySessionCookie = "Not Received from Envoy or not valid";
      if (EnvoySessionIdCookie != "") {
        msgEnvoySessionCookie = "Ok Received from Envoy";
      }
      if (EnphaseUser == "") {
        msgTokenEnphase = "Not Requested";
        msgEnvoySessionCookie = "Not Requested";
      }

      S += RS + msgTokenEnphase;
      S += RS + msgEnvoySessionCookie;

      S += RS + "AVG: " + String(EnvoyDureeDerniereConnexionRenouveleeMs.avg) + " ms | LAST: " + String(EnvoyDureeDerniereConnexionRenouveleeMs.last);
      S += RS + "AVG: " + String(EnvoyDureeDerniereConnexionReutiliseeMs.avg) + " ms | LAST: " + String(EnvoyDureeDerniereConnexionReutiliseeMs.last);
      S += RS + "AVG: " + String(EnvoyDureeDerniereRequeteViaAuthBearerMs.avg) + " ms | LAST: " + String(EnvoyDureeDerniereRequeteViaAuthBearerMs.last);
      S += RS + "AVG: " + String(EnvoyDureeDerniereRequeteViaSessionCookieMs.avg) + " ms | LAST: " + String(EnvoyDureeDerniereRequeteViaSessionCookieMs.last);
      S += RS + "AVG: " + String(EnvoyDureeDernierJsonParsingMs.avg) + " ms | LAST: " + String(EnvoyDureeDernierJsonParsingMs.last);
      S += RS + "AVG: " + String(EnvoyDureeDerniereLectureCompleteMs.avg) + " ms | LAST: " + String(EnvoyDureeDerniereLectureCompleteMs.last);
      S += RS + "AVG: " + String(EnvoyIntervaleDernieresLecturesCompleteslMs.avg) + " ms | LAST: " + String(EnvoyIntervaleDernieresLecturesCompleteslMs.last);

      S += RS + EnvoyCompteTentativesConnexionRenouvelee;
      S += RS + EnvoyCompteTentativesRequeteAuthBearer;
      S += RS + EnvoyCompteTentativesLectureComplete;
      S += RS + EnvoyCompteSuccesLectureComplete;
      S += RS + EnvoyCompteErreurEchecConnect;
      S += RS + EnvoyCompteErreurConnectionClosed;
      S += RS + EnvoyCompteErreurTimeout;
      if (EnvoyCompteTentativesLectureComplete > 0) {
        S += RS + String(100.f*EnvoyCompteErreurConnectionClosed/EnvoyCompteTentativesLectureComplete);
        S += RS + String(100.f*EnvoyCompteErreurTimeout/EnvoyCompteTentativesLectureComplete);
        S += RS + String(100.f*EnvoyCompteTentativesConnexionRenouvelee/EnvoyCompteTentativesLectureComplete);
      } else {
        S += RS + "NA" + RS + "NA" + RS + "NA";
      }
      

    }
    if (Source_data == "SmartG") {
      S += GS + SG_dataBrute;
    }
    if (Source_data == "HomeW") {
      S += GS + HW_dataBrute;
    }
    if (Source_data == "ShellyEm" || Source_data == "ShellyPro") {
      S += GS + ShEm_dataBrute;
    }
#endif
    if (Source_data == "Zendure") {
      S += GS + Zendure_dataBrute;
    }
#ifndef ROUTEUR_BUILD_LIGHT
    if (Source_data == "UxIx3") {
      S += GS + MK333_dataBrute;
    }
    if (Source_data == "Pmqtt") {
      S += GS + P_MQTT_Brute;
    }
#endif
  }

  server.send(200, "text/html", S);
}
#ifndef ROUTEUR_NO_HISTOGRAMMES
void handleAjaxHisto48h() {  // Envoi Historique de 50h (600points) toutes les 5mn
  String S = "";
  String T = "";
  String U = "";
  String Ouverture = "";
  String Pmaxi = String(PuisMaxS_M) + RS + String(PuisMaxI_M) + RS + String(PuisMaxS_T) + RS + String(PuisMaxI_T);
  int iS = IdxStockPW;
  for (int i = 0; i < 600; i++) {
    S += String(tabPw_Maison_5mn[iS]) + ",";
    T += String(tabPw_Triac_5mn[iS]) + ",";
    iS = (1 + iS) % 600;
  }

  for (int canal = 0; canal < 4; canal++) {
    iS = IdxStockPW;
    for (int i = 0; i < 600; i++) {
      U += String(float(tabTemperature_5mn[canal][iS]) * 0.1) + ",";
      iS = (1 + iS) % 600;
    }
    U += String(temperature[canal]) + "|";
  }
  for (int i = 0; i < NbActions; i++) {
    if ((LesActions[i].Actif > 0) && (ITmode > 0 || i > 0)) {
      iS = IdxStockPW;
      if (LesActions[i].Actif > 0) {
        Ouverture += GS;
        for (int j = 0; j < 600; j++) {
          Ouverture += String(tab_histo_ouverture[i][iS]) + RS;
          iS = (1 + iS) % 600;
        }
        Ouverture += LesActions[i].Titre;
      }
    }
  }


  server.send(200, "text/html", Pmaxi + GS + S + GS + T + GS + U + Ouverture);
}
#endif
void handleAjaxDebugRoutage() {
  JsonDocument doc;
  doc["heure"] = HeureCouranteDeci;
  doc["puissance"] = float(PuissanceS_M - PuissanceI_M);
  doc["tarif"] = LTARF;
  doc["modeVacances"] = ModeVacances;
  doc["reserveZendure"] = ReserveBatterieZendure;
  doc["puissanceMaxSoutirage"] = PuissanceMaxSoutirage;

  JsonArray actions = doc["actions"].to<JsonArray>();
  for (int i = 0; i < NbActions; i++) {
    const EtatDebugRoutage &etat = EtatRoutageDebug[i];
    JsonObject action = actions.add<JsonObject>();
    action["id"] = i;
    action["nom"] = LesActions[i].Titre;
    action["actif"] = etat.actif;
    action["mode"] = LesActions[i].Actif;
    action["canalTemp"] = etat.canalTemp;
    action["temperature"] = etat.temperature;
    action["periode"] = etat.periode;
    action["typeConfigure"] = etat.typeConfigure;
    action["typeEffectif"] = etat.typeEffectif;
    action["vmin"] = etat.vmin;
    action["vmax"] = etat.vmax;
    action["puissanceAction"] = etat.puissanceAction;
    action["reserveW"] = etat.reserveW;
    action["erreur"] = etat.erreur;
    action["integral"] = etat.integral;
    action["proportionnel"] = etat.proportionnel;
    action["derivee"] = etat.derivee;
    action["retardF"] = etat.retardF;
    action["retard"] = etat.retard;
    action["ouverture"] = 100 - etat.retard;
    action["enRoutage"] = etat.enRoutage;

    JsonArray motifs = action["motifs"].to<JsonArray>();
    if (etat.motifs & DEBUG_PERIODE) motifs.add("periode_ok");
    if (etat.motifs & DEBUG_TEMPERATURE_INVALIDE) motifs.add("temperature_invalide");
    if (etat.motifs & DEBUG_TARIF) motifs.add("tarif_exclu");
    if (etat.motifs & DEBUG_CONDITION_EXTERNE) motifs.add("condition_externe");
    if (etat.motifs & DEBUG_VACANCES) motifs.add("vacances_on_exclu");
    if (etat.motifs & DEBUG_FORCE_OFF) motifs.add("force_off");
    if (etat.motifs & DEBUG_FORCE_ON) motifs.add("force_on");
    if (etat.motifs & DEBUG_SECURITE_TEMPERATURE) motifs.add("securite_temperature");
    if (etat.motifs & DEBUG_RESERVE_ZENDURE) motifs.add("reserve_zendure");
    if (etat.motifs & DEBUG_SECURITE_SOUTIRAGE) motifs.add("securite_soutirage");
  }

  String reponse;
  serializeJson(doc, reponse);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", reponse);
}

void handleAjaxESP32() {  // Envoi des dernières infos sur l'ESP32
  IT10ms = 0;
  IT10ms_in = 0;
  String S = "";
  float H = float(T_On_seconde) / 3600.0;
  String coeur0 = String(int(previousTimeRMSMin)) + ", " + String(int(previousTimeRMSMoy)) + ", " + String(int(previousTimeRMSMax));
  String coeur1 = String(int(previousLoopMin)) + ", " + String(int(previousLoopMoy)) + ", " + String(int(previousLoopMax));
  String acces = "";
  String Mac = "";
  String adr = "";
  if (ESP32_Type == 10) {
    acces = " " + RS + " " + RS + " ";
    Mac = Ethernet.macAddress();
    adr = Ethernet.localIP().toString() + US + hostname + US + "" + RS + Ethernet.gatewayIP().toString() + RS + Ethernet.subnetMask().toString();
  } else {
    acces = WiFi.RSSI() + RS + WiFi.BSSIDstr() + RS + WiFi.channel();
    Mac = WiFi.macAddress();
    adr = WiFi.localIP().toString() + US + hostname + US + WiFi.globalIPv6().toString() + RS + WiFi.gatewayIP().toString() + RS + WiFi.subnetMask().toString();
  }
  S += String(H) + RS + String(ESP32_Type) + RS + acces + RS + Mac + RS + ssid + RS + adr;
  S += RS + coeur0 + RS + coeur1 + RS + "inutil" + RS;
  S += String(esp_get_free_internal_heap_size()) + RS + String(esp_get_minimum_free_heap_size()) + RS;
  delay(15);  // Comptage interruptions
  if (IT10ms_in > 0) {
    S += String(IT10ms_in) + "/" + String(IT10ms);
  } else {
    S += "Pas de Triac";
  }
  if (ITmode > 0) {
    S += RS + "Secteur";
  } else {
    S += RS + "Horloge ESP";
  }
  S += RS + String(Nbr_DS18B20);
  S += RS + AllTemp + GS;
  int j = idxMessage;
  for (int i = 0; i < 10; i++) {
    S += RS + MessageH[j];
    j = (j + 1) % 10;
  }
  S += GS;
  for (int i = 1; i < LES_ROUTEURS_MAX; i++) {
    if (RMS_IP[i] > 0) {
      String nom = "", after;
      SplitS(RMS_NomEtat[i], nom, US, after);
      S += nom + " (" + IP2String(RMS_IP[i]) + ") " + ES + String(RMS_Note[i]) + "/" + String(RMS_NbCx[i]) + RS;
    }
  }

  server.send(200, "text/html", S);
}
void handleAjaxHisto1an() {  // Envoi Historique Energie quotiiienne sur 1 an 370 points
  envoyerHistoriqueEnergie(server);  // envoi direct depuis la fonction qui produit les données
}
void handleAjaxData() {  // Données page d'accueil
  DIAGNOSTIC_CHRONO(AjaxData);
  String DateLast = "Attente d'une mise à l'heure par internet";
  if (Horloge == 1)
    DateLast = "Attente d'une mise à l'heure par le Linky";
  if (ModeReseau == 0 && WiFi.getMode() != WIFI_STA)
    DateLast = "Sélectionnez un réseau <a href='/Wifi'>Wifi</a>";
  if (Horloge > 1 && Horloge < 5)
    DateLast = "Attente d'une mise à l'heure  <a href='/Heure' >manuellement</a> ";
  if (Horloge == 5)
    DateLast = "Attente d'une mise à l'heure un ESP externe (maître)";
  if (HeureValide) {
    DateLast = DATE;
  }
  String S = LesTemperatures();
  S = "Deb" + RS + DateLast + RS + Source_data + RS + LTARF + RS + STGEt + RS + S + RS + String(Pva_valide);
  S += GS + String(PuissanceS_M) + RS + String(PuissanceI_M) + RS + String(PVAS_M) + RS + String(PVAI_M);
  S += RS + String(EnergieJour_M_Soutiree) + RS + String(EnergieJour_M_Injectee) + RS + String(Energie_M_Soutiree) + RS + String(Energie_M_Injectee);
  if (Source_data == "UxIx2" || ((Source_data == "ShellyEm" || Source_data == "ShellyPro") && EnphaseSerial.toInt() != 3)) {  // UxIx2 ou Shelly monophasé avec 2 sondes
    S += GS + String(PuissanceS_T) + RS + String(PuissanceI_T) + RS + String(PVAS_T) + RS + String(PVAI_T);
    S += RS + String(EnergieJour_T_Soutiree) + RS + String(EnergieJour_T_Injectee) + RS + String(Energie_T_Soutiree) + RS + String(Energie_T_Injectee);
  } else {
    S +=GS +"Fake";
  }
  // --- NOUVEAU GROUPE --- MC gestion du triphasé
	S += GS +FS
    + String(Tension_M) + RS + String(Intensite_M)
    + RS + String(Tension_M1) + RS + String(Intensite_M1)
    + RS + String(Tension_M2) + RS + String(Intensite_M2)
    + RS + String(Tension_M3) + RS + String(Intensite_M3);
	if (Source_data == "UxIx2" || ((Source_data == "ShellyEm" || Source_data == "ShellyPro") && EnphaseSerial.toInt() != 3)) {  // UxIx2 ou Shelly monophasé avec 2 sondes
    S += RS + String(Tension_T) + RS + String(Intensite_T) ;
	}
// --- FIN ---
  S += FS + "Fin\r";
	S += GS
	  + String(ZendurePuissanceSolaireValide ? ZendurePuissanceSolaire : 0.0F)
	  + RS + (ZendurePuissanceSolaireValide ? "1" : "0")
	  + RS + String(ZendurePuissanceBatterieValide ? PwBattery : 0.0F)
	  + RS + (ZendurePuissanceBatterieValide ? "1" : "0")
	  + RS + String(EnergieSolaireZendureValide ? EnergieSolaireZendureJourWh : 0.0)
	  + RS + (EnergieSolaireZendureValide ? "1" : "0")
	  + RS + String(EnergieBatterieZendureValide ? EnergieBatterieZendureJourWh : 0.0)
	  + RS + (EnergieBatterieZendureValide ? "1" : "0");

  double consommationPelletsJour = 0;
  const bool consommationPelletsJourValide =
    LireConsommationPelletsJour(consommationPelletsJour);
  double compteurPellets = 0;
  const bool compteurPelletsValide = LireDernierCompteurPellets(compteurPellets);
  S += GS + (consommationPelletsJourValide ? String(consommationPelletsJour, 2) : "")
    + RS + (consommationPelletsJourValide ? "1" : "0")
    + RS + (compteurPelletsValide ? String(compteurPellets, 2) : "")
    + RS + (compteurPelletsValide ? "1" : "0");

  server.send(200, "text/html", S);
}
void handleAjax_etatActions() {
  DIAGNOSTIC_CHRONO(AjaxActions);
  int Force = server.arg("Force").toInt();
  int NumAction = server.arg("NumAction").toInt();
  ExtraitCookie();
  if (Force != 0) {
    if (Force != 1 && Force != -1) {
      server.send(400, "text/plain", "Commande de forçage invalide.");
      return;
    }
    if (CleAccesRef != CleAcces) {
      server.send(403, "text/plain", "Accès refusé. Connectez-vous depuis la page Actions.");
      return;
    }
    if (NumAction < 0 || NumAction >= NbActions ||
        LesActions[NumAction].Actif == 0 || (ITmode == 0 && NumAction == 0)) {
      server.send(400, "text/plain", "Action invalide ou inactive.");
      return;
    }
    if (Force > 0) {
      if (LesActions[NumAction].tOnOff < 0) {
        LesActions[NumAction].tOnOff = 0;
      } else {
        LesActions[NumAction].tOnOff += 30;
      }
    } else {
      if (LesActions[NumAction].tOnOff > 0) {
        LesActions[NumAction].tOnOff = 0;
      } else {
        LesActions[NumAction].tOnOff -= 30;
      }
    }
    LesActions[NumAction].Prioritaire();
  }
  int NbActifs = 0;
  String S = "";
  String On_;
  for (int i = 0; i < NbActions; i++) {
    if ((LesActions[i].Actif > 0) && (ITmode > 0 || i > 0)) {  // Pas de Triac en synchro horloge interne
      S += String(i) + RS + LesActions[i].Titre + RS;
      if (LesActions[i].Actif == 1 && i > 0) {
        if (LesActions[i].On) {
          S += "On" + RS;
        } else {
          S += "Off" + RS;
        }
      } else {
        S += String(100 - Retard[i]) + RS;
      }
      S += String(LesActions[i].tOnOff) + RS;
      S += String(int(LesActions[i].H_OuvreRoutage * 100.0)) + RS;
      S += String(static_cast<unsigned long>(LesActions[i].PuissanceNominale * LesActions[i].H_OuvreRoutage + 0.5f)) + RS;
      S += String(int(LesActions[i].H_OuvreForce * 100.0)) + RS;
      S += String(static_cast<unsigned long>(LesActions[i].PuissanceNominale * LesActions[i].H_OuvreForce + 0.5f)) + RS;
      S += String(LesActions[i].PuissanceNominale) + RS;
      S += GS;
      NbActifs++;
    }
  }
  String LesTemp = LesTemperatures();
  S = LesTemp + GS + String(Source_data) + GS + String(RMSextIP) + GS + NbActifs + GS + S;

  server.send(200, "text/html", S);
}
void handleAjax_etatActionX() {
  int NumAction = server.arg("NumAction").toInt();
  byte Actif = 0;
  int Ouvre = 0;
  int Hequiv = 0;
  if (NumAction < NbActions) {
    Actif = LesActions[NumAction].Actif;
    Ouvre = 100 - Retard[NumAction];
    Hequiv = int(100 * LesActions[NumAction].H_Ouvre);
  }
  String S = String(Actif) + GS + String(Ouvre) + GS + String(Hequiv);

  server.send(200, "text/html", S);
}
void handleForceAction() {
  int Force = server.arg("Force").toInt();
  int NumAction = server.arg("NumAction").toInt();
  if (NumAction < NbActions) {
    LesActions[NumAction].tOnOff = Force;
  }

  server.send(200, "text/html", "Force");
}
void handleShowAction() {
  int NumAction = server.arg("NumAction").toInt();

  server.send(200, "text/html", String(round(LastErrorPw[NumAction])) + RS + String(Propor[NumAction]) + RS + String(IntegrErrorPw[NumAction]) + RS + String(DeriveF[NumAction]));
  LastShowActionMillis = millis();
}
void handleUpdateK() {
  int iAct = server.arg("iAct").toInt();
  LesActions[iAct].Kp = server.arg("Kp").toInt();
  LesActions[iAct].Ki = server.arg("Ki").toInt();
  LesActions[iAct].Kd = server.arg("Kd").toInt();

  server.send(200, "text/html", "Ok UpdateK");
}
void handleAjaxTemperature() {
  String LesTemp = LesTemperatures();

  server.send(200, "text/html", GS + LesTemp + RS);
}
void handleRestart() {  // Eventuellement Reseter l'ESP32 à distance

  server.send(200, "text/plain", "OK Reset. Attendez.");
  delay(1000);
  ReseT("Reset Demandé par le Web");
}

#ifndef ROUTEUR_NO_HISTOGRAMMES
void handleAjaxData10mn() {  // Envoi Historique de 10mn (300points)Energie Active Soutiré - Injecté
  String S = "";
  String T = "";
  String Ouverture = "";
  int iS = IdxStock2s;
  for (int i = 0; i < 300; i++) {
    S += String(tabPw_Maison_2s[iS]) + ",";
    S += String(tabPva_Maison_2s[iS]) + ",";
    T += String(tabPw_Triac_2s[iS]) + ",";
    T += String(tabPva_Triac_2s[iS]) + ",";
    iS = (1 + iS) % 300;
  }
  for (int i = 0; i < NbActions; i++) {
    if (LesActions[i].Actif > 0) {
      iS = IdxStock2s;
      Ouverture += GS + String(i) + ES;
      for (int j = 0; j < 300; j++) {
        Ouverture += String(tab_histo_2s_ouverture[i][iS]) + RS;
        iS = (1 + iS) % 300;
      }
    }
  }

  server.send(200, "text/html", Source_data + GS + S + GS + T + Ouverture);
}
#endif
void handleAjaxNoms() {
  Liste_NomsEtats(0);  // Les noms de ce routeur
  String S = GS + RMS_NomEtat[0] + "\r";

  server.send(200, "text/html", S);
}

void handleActions() {
  lectureCookie(ActionsHtml);
}
void handleActionsJS1() {
  CacheEtClose(300);
  SendGzipJS(ActionsJS1_gz, ActionsJS1_gz_len);
}
void handleActionsJS2() {
  CacheEtClose(300);
  SendGzipJS(ActionsJS2_gz, ActionsJS2_gz_len);
}
void handleActionsJS3() {
  CacheEtClose(300);
  SendGzipJS(ActionsJS3_gz, ActionsJS3_gz_len);
}
void handleActionsJS4() {
  CacheEtClose(300);
  SendGzipJS(ActionsJS4_gz, ActionsJS4_gz_len);
}



void handlePinsActionsJS() {  // Pins disponibles
  String S = "var Pins=[0,-1];";
  if (ESP32_Type == 1)
    S = "var Pins=[0,4,5,13,14,16,17,21,22,23,25,26,27,-1];";
  if (ESP32_Type == 2 || ESP32_Type == 3)
    S = "var Pins=[0,4,5,13,14,16,17,18,19,21,22,25,26,27,32,33,-1];";
  if (ESP32_Type == 4 || ESP32_Type == 5)
    S = "var Pins=[0,5,18,19,22,23,27,-1];";  //Ecran 2.8
  if (ESP32_Type >= 6 && ESP32_Type <= 8)
    S = "var Pins=[0,5,18,19,21,22,23,-1];";  //Ecran 2.4
  if (ESP32_Type == 9 || ESP32_Type == 101)  
    S= "var Pins=[0,4,5,16,17,18,19,21,22,23,-1];"; //Ecran 2.8 capacitif
  if (ESP32_Type == 10)
    S = "var Pins=[0,5,12,14,17,32,33,-1];";

  server.send(200, "text/javascript", S);
}


void handlePara() {
  lectureCookie(ParaHtml);
  Serial.print("Clé accès reçue :" + CleAcces);
  Serial.println("  Attendue :" + CleAccesRef);
  previousTempMillis = millis() - 120000;
}
void handlePureControl() {
  lectureCookie(PureControlHtml);
}
bool AuthentifierConfiguration() {
  ExtraitCookie();
  if (CleAcces != CleAccesRef) {
    server.send(403, "text/plain", "Accès refusé");
    return false;
  }
  return true;
}
void handlePureControlConfig() {
  if (!AuthentifierConfiguration()) return;

  JsonDocument document;
  document["clientId"] = PureControlClientId;
  document["clientSecretConfigured"] = PureControlClientSecret.length() > 0;
  document["periodeMinutes"] = PureControlPeriodeMinutes;
  document["pelletIP"] = PureControlPelletIP;
  document["pelletId"] = PureControlPelletId;
  document["pelletPeriodeMinutes"] = PureControlPelletPeriodeMinutes;
  JsonArray nomsCanaux = document["nomsCanaux"].to<JsonArray>();
  JsonArray elements = document["elements"].to<JsonArray>();
  for (int i = 0; i < 4; i++) {
    nomsCanaux.add(nomTemperature[i]);
    JsonObject element = elements.add<JsonObject>();
    element["canal"] = PureControlCanal[i];
    element["id"] = PureControlId[i];
  }
  String reponse;
  serializeJson(document, reponse);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", reponse);
}

void handlePureControlSave() {
  if (!AuthentifierConfiguration()) return;

  JsonDocument document;
  DeserializationError erreur = deserializeJson(document, server.arg("plain"));
  if (erreur) {
    server.send(400, "text/plain", "Configuration JSON invalide");
    return;
  }

  if (!document["clientId"].is<const char *>() ||
      !document["clientSecret"].is<const char *>() ||
      !document["clearCredentials"].is<bool>()) {
    server.send(400, "text/plain", "Identifiants OAuth invalides.");
    return;
  }
  String clientId = document["clientId"].as<String>();
  String secretRecu = document["clientSecret"].as<String>();
  const bool effacerIdentifiants = document["clearCredentials"].as<bool>();
  if (clientId.length() > 128 || secretRecu.length() > 256) {
    server.send(400, "text/plain", "L'identifiant ou le secret OAuth dépasse la longueur maximale.");
    return;
  }
  for (size_t i = 0; i < clientId.length(); i++) {
    if (clientId[i] < 0x21 || clientId[i] > 0x7e) {
      server.send(400, "text/plain", "Le Client ID ne doit contenir ni espace ni caractère de contrôle.");
      return;
    }
  }
  for (size_t i = 0; i < secretRecu.length(); i++) {
    if (secretRecu[i] < 0x21 || secretRecu[i] > 0x7e) {
      server.send(400, "text/plain", "Le secret OAuth ne doit contenir ni espace ni caractère de contrôle.");
      return;
    }
  }
  String clientSecret = PureControlClientSecret;
  if (effacerIdentifiants) {
    clientId = "";
    clientSecret = "";
  } else if (secretRecu.length() > 0) {
    clientSecret = secretRecu;
  } else if (clientId.length() == 0) {
    clientSecret = "";
  } else if (clientId != PureControlClientId) {
    server.send(400, "text/plain", "Saisissez le secret correspondant au nouveau Client ID.");
    return;
  }
  if ((clientId.length() == 0) != (clientSecret.length() == 0)) {
    server.send(400, "text/plain", "Le Client ID et le secret doivent être configurés ensemble.");
    return;
  }
  if (!document["periodeMinutes"].is<int>()) {
    server.send(400, "text/plain", "Période d'envoi invalide");
    return;
  }
  int periodeRecue = document["periodeMinutes"].as<int>();
  if (periodeRecue < 0 || periodeRecue > 1440) {
    server.send(400, "text/plain", "La période doit être comprise entre 0 et 1440 minutes.");
    return;
  }
  unsigned int periode = static_cast<unsigned int>(periodeRecue);

  if (!document["pelletIP"].is<const char *>() ||
      !document["pelletId"].is<const char *>() ||
      !document["pelletPeriodeMinutes"].is<int>()) {
    server.send(400, "text/plain", "Configuration pellets invalide.");
    return;
  }
  String pelletIP = document["pelletIP"].as<String>();
  IPAddress adressePellets;
  if (pelletIP.length() == 0 || pelletIP.length() > 15 || !adressePellets.fromString(pelletIP)) {
    server.send(400, "text/plain", "L'adresse IP du boîtier pellets est invalide.");
    return;
  }
  String pelletId = document["pelletId"].as<String>();
  if (pelletId.length() > 0 && !IdentifiantPureControlValide(pelletId)) {
    server.send(400, "text/plain", "L'ID PureControl pellets doit être numérique et non nul.");
    return;
  }
  int pelletPeriodeRecue = document["pelletPeriodeMinutes"].as<int>();
  if (pelletPeriodeRecue < 0 || pelletPeriodeRecue > 1440) {
    server.send(400, "text/plain", "La période pellets doit être comprise entre 0 et 1440 minutes.");
    return;
  }
  unsigned int pelletPeriode = static_cast<unsigned int>(pelletPeriodeRecue);

  JsonArrayConst elements = document["elements"].as<JsonArrayConst>();
  if (elements.isNull() || elements.size() != 4) {
    server.send(400, "text/plain", "Quatre éléments de configuration sont requis.");
    return;
  }

  int canaux[4];
  String identifiants[4];
  for (int i = 0; i < 4; i++) {
    JsonObjectConst element = elements[i];
    if (!element["canal"].is<int>() || !element["id"].is<const char *>()) {
      server.send(400, "text/plain", "Canal ou ID invalide.");
      return;
    }
    canaux[i] = element["canal"].as<int>();
    identifiants[i] = element["id"].as<String>();
    if (canaux[i] < -1 || canaux[i] > 3 || identifiants[i].length() > 10) {
      server.send(400, "text/plain", "Canal ou ID hors limites.");
      return;
    }
    if (identifiants[i].length() > 0) {
      bool chiffres = true;
      for (size_t j = 0; j < identifiants[i].length(); j++) {
        if (identifiants[i][j] < '0' || identifiants[i][j] > '9') chiffres = false;
      }
      bool nonNul = false;
      for (size_t j = 0; j < identifiants[i].length(); j++) {
        if (identifiants[i][j] != '0') nonNul = true;
      }
      if (!chiffres || !nonNul || canaux[i] < 0) {
        server.send(400, "text/plain", "Un ID doit être numérique et associé à un canal.");
        return;
      }
      for (int precedent = 0; precedent < i; precedent++) {
        if (identifiants[precedent] == identifiants[i]) {
          server.send(400, "text/plain", "Chaque ID PureControl doit être unique.");
          return;
        }
      }
      if (identifiants[i] == pelletId) {
        server.send(400, "text/plain", "L'ID PureControl pellets doit être différent des IDs température.");
        return;
      }
    }
  }

  String ancienClientId = PureControlClientId;
  String ancienClientSecret = PureControlClientSecret;
  unsigned int anciennePeriode = PureControlPeriodeMinutes;
  String anciennePelletIP = PureControlPelletIP;
  String ancienPelletId = PureControlPelletId;
  unsigned int anciennePelletPeriode = PureControlPelletPeriodeMinutes;
  int anciensCanaux[4];
  String anciensIdentifiants[4];
  for (int i = 0; i < 4; i++) {
    anciensCanaux[i] = PureControlCanal[i];
    anciensIdentifiants[i] = PureControlId[i];
    PureControlCanal[i] = canaux[i];
    PureControlId[i] = identifiants[i];
  }
  PureControlClientId = clientId;
  PureControlClientSecret = clientSecret;
  PureControlPeriodeMinutes = periode;
  PureControlPelletIP = pelletIP;
  PureControlPelletId = pelletId;
  PureControlPelletPeriodeMinutes = pelletPeriode;

  if (!RecordFichierParametres()) {
    PureControlClientId = ancienClientId;
    PureControlClientSecret = ancienClientSecret;
    PureControlPeriodeMinutes = anciennePeriode;
    PureControlPelletIP = anciennePelletIP;
    PureControlPelletId = ancienPelletId;
    PureControlPelletPeriodeMinutes = anciennePelletPeriode;
    for (int i = 0; i < 4; i++) {
      PureControlCanal[i] = anciensCanaux[i];
      PureControlId[i] = anciensIdentifiants[i];
    }
    server.send(500, "text/plain", "Impossible d'enregistrer la configuration.");
    return;
  }
  server.send(200, "application/json", "{\"saved\":true}");
}
void handleParaNew() {
  String EtatGpioInitial = String(Fpwm);
  for (int i = 1; i < NbActions; i++) {
    EtatGpioInitial += String(LesActions[i].Gpio) + String(LesActions[i].OutOn) + String(LesActions[i].OutOff);
  }
  DeserializeConfiguration(server.arg("plain"));
  server.send(200, "application/json", "{\"new_config\":\"ok\"}");
  int j = 1;
  for (int i = 1; i < LES_ROUTEURS_MAX; i++) {
    unsigned long ip = RMS_IP[i];
    RMS_IP[i] = 0;
    if (ip > 0 && ModeReseau < 2) {
      RMS_IP[j] = ip;
      j++;
    }
  }
  previousTempMillis = millis() - 60000;
  EcritureEnROM();
  if (Source != "Ext") {
    Source_data = Source;
  }

  LastHeureRTE = -1;
  if ((ESP32_Type >= 4 && ESP32_Type <= 9) || ESP32_Type==101) {
    int R=rotation;
    if (ESP32_Type ==9) R=(R+2)%4;
    lcd->setRotation(R);
    GoPage(NumPage);
  }
  //Test si modifs sur GPIOs
  String EtatGpioFinal = String(Fpwm);
  for (int i = 1; i < NbActions; i++) {
    EtatGpioFinal += String(LesActions[i].Gpio) + String(LesActions[i].OutOn) + String(LesActions[i].OutOff);
  }
  if (EtatGpioFinal != EtatGpioInitial) InitGPIOs();
  // Recherche des Noms (routeurs, températures,actions) des RMS partenaires
#ifndef ROUTEUR_BUILD_LIGHT
  IndexSource();
#endif
  Liste_des_Noms();
}

void handleCleUpdate() {
  lectureCookie("");

  server.send(200, "text/plain", "OKcle");
}
void handleParaJS1() {
  CacheEtClose(300);
  SendGzipJS(ParaJS1_gz, ParaJS1_gz_len);
}
void handleParaJS2() {
  CacheEtClose(300);
  SendGzipJS(ParaJS2_gz, ParaJS2_gz_len);
}
void handleParaCommunJS() {
  CacheEtClose(300);
  SendGzipJS(ParaCommunJS_gz, ParaCommunJS_gz_len);
}
void handleParaFixe() {  //Paramètres stockés en fichier
  if (!AuthentifierConfiguration()) return;
  File file = LittleFS.open("/parametres.json", "r");
  if (!file) {
    server.send(500, "text/plain", "Impossible de lire la configuration.");
    return;
  }
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", file.readString());
  file.close();
}
void handleajaxRAZhisto() {
  RAZ_Histo_Conso();
#ifndef ROUTEUR_NO_HISTOGRAMMES
  for (int i = 0; i < 600; i++) {
    tabPw_Maison_5mn[i] = 0;  // Puissance Active:Soutiré-Injecté toutes les 5mn
    tabPw_Triac_5mn[i] = 0;
    for (int j = 0; j < 4; j++) {
      tabTemperature_5mn[j][i] = 0;
    }
    for (int j = 0; j < LES_ACTIONS_LENGTH; j++) {
      tab_histo_ouverture[j][i] = 0;
    }
  }
  for (int i = 0; i < 300; i++) {
    tabPw_Maison_2s[i] = 0;   // Puissance Active: toutes les 2s
    tabPw_Triac_2s[i] = 0;    // Puissance Triac: toutes les 2s
    tabPva_Maison_2s[i] = 0;  // Puissance Active: toutes les 2s
    tabPva_Triac_2s[i] = 0;
    for (int j = 0; j < LES_ACTIONS_LENGTH; j++) {
      tab_histo_2s_ouverture[j][i] = 0;
    }
  }
#endif
  RAZ_JSY = true;

  server.send(200, "text/html", "OK");
}
void handleParaVar() {
  String localIP = WiFi.localIP().toString();
  if (ESP32_Type == 10)
    localIP = Ethernet.localIP().toString();
  JsonDocument conf;
  conf["Source_data"] = Source_data;
  conf["localIP"] = localIP;    //Ip explicit x.x.x.x
  conf["IP_Fixe"] = RMS_IP[0];  //Derniere IP connu si DHCP
  conf["LTARF"] = LTARF;        //Tarif
  conf["LTARFbin"] = LTARFbin;
  for (int c = 0; c < 4; c++) {
    conf["temperature"][c] = temperature[c];
  }
  int j = 0;
  for (int i = 0; i < LES_ROUTEURS_MAX; i++) {
    if (RMS_IP[i] > 0 && RMS_NomEtat[i] != "") {
      conf["IP_RMS"][j] = IP2String(RMS_IP[i]);
      conf["RMS_NomEtat"][j] = urlEncode(RMS_NomEtat[i]);  //Les caractères US etc ne passent pas dans le JSON
      j++;
    }
  }
  String Json;
  serializeJson(conf, Json);
  server.send(200, "application/json", Json);
}
void handleSetGpio() {
  int gpio = server.arg("gpio").toInt();
  int out = server.arg("out").toInt();
  String S = "Refut : gpio =" + String(gpio) + " out =" + String(out);
  if (gpio >= 0 && gpio <= 33 && out >= 0 && out <= 1) {
    pinMode(gpio, OUTPUT);
    digitalWrite(gpio, out);
    S = "OK : gpio =" + String(gpio) + " out =" + String(out);
  }

  server.send(200, "text/html", S);
}
void handleExport() {
  lectureCookie(ExportHtml);
}
void handleExport_file() {
  String S = "";
  String Fichier = server.arg("Fichier");
  if (server.arg("Delete") == "OK") {
    LittleFS.remove("/" + Fichier);
  } else {
    File file = LittleFS.open("/" + Fichier, "r");
    while (file.available()) {
      char c = file.read();
      S += String(c);
    }
    file.close();

    server.sendHeader("Content-Type", "application/octet-stream");
    server.sendHeader("Content-Disposition", "attachment; filename=\"" + server.arg("download") + "\"");
  }

  server.send(200, "application/json", S);
}
void handleListeFile() {
  String S = "";
  File root = LittleFS.open("/");
  File file = root.openNextFile();
  while (file) {
    S += file.name() + RS + String(file.size()) + GS;
    file = root.openNextFile();
  }
  S += FS + String(LittleFS.totalBytes());  // Espace total
  S += FS + String(LittleFS.usedBytes());   // Espace utilisé

  server.send(200, "text/javascript", S);
}
void handleAP_ScanWifi() {
  server.send(200, "text/html", Liste_AP);
}
bool Liste_WIFI() {  // Doit être fait avant toute connection WIFI depuis biblio ESP32 3.0.1
  int bestNetworkDb = -1000;
  bool bestFound = false;
  WIFIbug = 0;
  esp_task_wdt_reset();
  delay(1);
  int n = 0;
  WiFi.disconnect();
  delay(100);
  TelnetPrintln("Scan start");
  // WiFi.scanNetworks will return the number of networks found.
  n = WiFi.scanNetworks();
  TelnetPrintln("Scan done");
  Liste_AP = "";
  if (n == 0) {
    TelnetPrintln("Pas de réseau Wifi trouvé");
  } else {
    TelnetPrint(String(n));
    TelnetPrintln(" réseaux trouvés");
    TelnetPrintln("Nr | SSID         | RSSI | MAC | Channel");
    for (int i = 0; i < n; ++i) {
      // Print SSID and RSSI for each network found
      TelnetPrint(String(i + 1));
      TelnetPrint(" | ");
      TelnetPrint(String(WiFi.SSID(i)));
      TelnetPrint(" | ");
      TelnetPrint(String(WiFi.RSSI(i)));
      TelnetPrint(" | ");
      TelnetPrint(WiFi.BSSIDstr(i));
      TelnetPrint(" | ");
      TelnetPrintln(String(WiFi.channel(i)));
      Liste_AP += WiFi.SSID(i).c_str() + RS + String(WiFi.RSSI(i)) + RS + WiFi.BSSIDstr(i) + RS + String(WiFi.channel(i)) + GS;
      if (WiFi.SSID(i) == ssid) {
        if (WiFi.RSSI(i) > bestNetworkDb) {
          bestNetworkDb = WiFi.RSSI(i);
          memcpy(bestBSSID, WiFi.BSSID(i), 6);
          bestFound = true;
        }
      }
    }
  }
  WiFi.scanDelete();
  return bestFound;
}

void handleAP_SetWifi() {
  esp_task_wdt_reset();
  delay(1);
  TelnetPrintln("Set Wifi");
  String NewSsid = server.arg("ssid");
  NewSsid.trim();
  String NewPassword = server.arg("passe");
  NewPassword.trim();
  TelnetPrintln(NewSsid);
  TelnetPrintln(NewPassword);
  ssid = NewSsid;
  password = NewPassword;
  ModeReseau = 0;
  EcritureEnROM();
  StockMessage("Wifi Begin : " + ssid);
  WiFi.begin(ssid.c_str(), password.c_str());
  unsigned long newstartMillis = millis();
  while (WiFi.status() != WL_CONNECTED && (millis() - newstartMillis < 20000)) {  // Attente connexion au Wifi
    Serial.write('!');
    Gestion_LEDs();
    TelnetPrint(String(WiFi.status()));
    delay(300);
  }
  TelnetPrintln("");
  String S = "";
  if (WiFi.status() == WL_CONNECTED) {
    TelnetPrint("IP address: ");
    String IP = WiFi.localIP().toString();
    TelnetPrintln(IP);
    S = "Ok" + RS;
    S += "ESP 32 connecté avec succès au wifi : " + ssid + " avec l'adresse IP : " + IP;
    S += "<br><br> Connectez vous au wifi : " + ssid;
    S += "<br><br> Cliquez sur l'adresse : <a href='http://" + IP + "' >http://" + IP + "</a>";
    dhcpOn = 1;
    ModeReseau = 0;  // A priori
    EcritureEnROM();
  } else {
    S = "No" + RS + "ESP32 non connecté à :" + ssid + "<br>";
  }

  server.send(200, "text/html", S);
  delay(1000);
  ReseT("Reset suite au changement de WiFi");
}

void handleHeure() {
  lectureCookie(HeureHtml);
}
void handleHourUpdate() {
  String New_H = server.arg("New_H");
  String New_J = server.arg("New_J");
  Horloge = server.arg("Horloge").toInt();
  if (Horloge == 0) {
    idxFuseau = server.arg("idxFuseau").toInt();
    ntpServer = server.arg("ntpServer");
  }
  MiseAheure(New_H, New_J);
  EcritureEnROM();
  server.send(200, "text/plain", "OKheure");
}

void handleCouleurs() {
  lectureCookie(CouleursHtml);
}
void handleCommunCouleurJS() {  // Code Javascript
  CacheEtClose(300);
  SendGzipJS(CommunCouleurJS_gz, CommunCouleurJS_gz_len);
}
void handleCouleursAjax() {

  server.send(200, "text/javascript", Couleurs);  // tableau des couleurs
}
void handleCouleurUpdate() {
  Couleurs = server.arg("couleurs");
  if (Couleurs.length()==0) Couleurs=String(CouleurDefaut);
  EcritureEnROM();

  server.send(200, "text/plain", "OK couleurs");
  if ((ESP32_Type >= 4 && ESP32_Type <= 9)||ESP32_Type==101) SetCouleurs();
}
void handleCommunCSS() {
  CacheEtClose(60);
  String S = "* {box-sizing: border-box;}\n";
  S += "body {font-size:150%;text-align:center;width:100%;max-width:1000px;margin:auto;padding:10px;background:linear-gradient(";
  if (Couleurs == "") {
    S += "#000033,#77b5fe,#000033";
  } else {
    S += "#" + Couleurs.substring(12, 18) + ",#" + Couleurs.substring(6, 12) + ",#" + Couleurs.substring(12, 18);
  }
  S += ");background-attachment:fixed;color:";
  if (Couleurs == "") {
    S += "#ffffff";
  } else {
    S += "#" + Couleurs.substring(0, 6);
  }
  S += ";}\n";
  server.send(200, "text/css", S + CommunCSS);
}

void handleFavicon() {
  CacheEtClose(86400);  // Icone fixe (change seulement au reflash) : mise en cache 1 jour
  server.send(200, "image/svg+xml", Favicon);
}
void handleFavicon192() {
  CacheEtClose(86400);  // Icone fixe (change seulement au reflash) : mise en cache 1 jour
  server.send(200, "image/svg+xml", Favicon192);
}
void handleManifest() {
  CacheEtClose(86400);  // Manifest fixe (change seulement au reflash) : mise en cache 1 jour
  server.send(200, "application/json", Manifest);
}
void handleNotFound() {  // Page Web pas trouvé
  String message = "Fichier non trouvé\n\n";
  message += "URI: ";
  message += server.uri();
  message += "\nMethod: ";
  message += (server.method() == HTTP_GET) ? "GET" : "POST";
  message += "\nArguments: ";
  message += server.args();
  message += "\n";
  for (uint8_t i = 0; i < server.args(); i++) {
    message += " " + server.argName(i) + ": " + server.arg(i) + "\n";
  }

  server.send(404, "text/plain", message);
}

void CacheEtClose(int32_t seconde) {
  server.sendHeader("Cache-Control", "max-age=" + String(seconde));
}
// Envoie un asset JS pré-compressé en gzip (généré par tools/build_gzip_assets.py
// à partir de web_assets/*.js) : réduit fortement le volume transféré sur le WiFi,
// le navigateur décompresse lui-même grâce à l'en-tête Content-Encoding.
void SendGzipJS(const uint8_t* data, size_t len) {
  server.sendHeader("Content-Encoding", "gzip");
  server.send_P(200, "text/javascript", (PGM_P)data, len);
}
void lectureCookie(const char* S) {
  DIAGNOSTIC_CHRONO(Html);
  ExtraitCookie();
  if (S != nullptr && S[0] != '\0') {

    if (CleAccesRef == CleAcces) {
      server.send_P(200, "text/html", S);
    } else {
      server.send_P(200, "text/html", ParaCleHtml);  // Demande clé d'acces / mot de passe
    }
  }
}

void ExtraitCookie() {
  CleAcces = "";
  if (server.hasHeader("Cookie")) {
    String cookie = server.header("Cookie");
    cookie.trim();
    int p = cookie.indexOf("CleAcces=");
    if (p >= 0) {
      CleAcces = cookie.substring(p + 9);
      CleAcces = urlDecode(CleAcces);
    }
    CleAcces.trim();
  }
}

// class pour découper au format chunked attendu par navigateur
class ChunkedWriter : public Print {
  public:
    ChunkedWriter(WiFiClient& client) : _client(client), _pos(0) {}

    size_t write(uint8_t c) override {  // receptionne les octets un par un
      _buffer[_pos++] = c;
      if (_pos == 512) flushChunk(); // Envoie un chunk dès que le buffer est plein
      return 1;
    }

    size_t write(const uint8_t* buffer, size_t size) override {
      for (size_t i = 0; i < size; i++) write(buffer[i]);
      return size;
    }

    void finalise() {
      flushChunk(); // Envoie le reste du buffer
      _client.print("0\r\n\r\n"); // Marqueur de fin HTTP
    }

  private:
    void flushChunk() {
      if (_pos == 0) return;
      _client.print(_pos, HEX);
      _client.print("\r\n");
      _client.write(_buffer, _pos);
      _client.print("\r\n");
      _pos = 0;
    }

    WiFiClient& _client;
    uint8_t _buffer[512]; // Buffer de 512 octets (bon compromis RAM/Vitesse)
    size_t _pos;
};

void envoyerHistoriqueEnergie(WebServer &serverRef) {
  DIAGNOSTIC_CHRONO(Historique);
  JsonDocument doc;

  // //Vue par jour/mois Soutiré et Injecté (LittleFS)
  int M0 = DateAMJ.substring(4, 6).toInt();
  int an0 = DateAMJ.substring(0, 4).toInt();
  String ligne;
  ligne.reserve(64);

  for (int M = -2; M <= 0; M++) {
    int M1 = M0 + M;
    int an1 = an0;
    if (M1 < 1) { M1 += 12; an1--; }
    
    char fileName[32];
    snprintf(fileName, sizeof(fileName), "/Mois_Wh_%04d%02d.csv", an1, M1);

    if (LittleFS.exists(fileName)) {
      File file = LittleFS.open(fileName, "r");
      while (file.available()) {
        ligne = file.readStringUntil('\n');
        ligne.trim();
        if (ligne.length() > 10 && ligne.indexOf("Date,") == -1) {
          doc["EnergieJour"].add(ligne);
        }
      }
      file.close();
    }
  }

  if (doc["EnergieJour"].isNull()) doc["EnergieJour"] = "";

  serverRef.setContentLength(CONTENT_LENGTH_UNKNOWN);
  serverRef.sendHeader("Transfer-Encoding", "chunked");
  serverRef.send(200, "application/json", ""); 

  NetworkClient client = serverRef.client(); 
  ChunkedWriter writer(client);
  
  // Sérialisation directe
  serializeJson(doc, writer);

  //envoie le marqueur "0"
  writer.finalise();
}
