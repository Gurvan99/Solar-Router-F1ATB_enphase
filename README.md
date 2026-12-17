# ⚡ Routeur Photovoltaïque F1ATB

Routeur photovoltaïque basé sur **ESP32**, permettant d’optimiser l’autoconsommation d’une installation solaire en redirigeant les surplus de production vers des charges (chauffe-eau, chauffage, pompe, etc.) au lieu de les injecter sur le réseau.

[**Détails Routeur F1ATB**](https://f1atb.fr/fr)

---

## 🚀 Fonctionnalités principales

- 🔋 **Optimisation automatique de l’autoconsommation**
  - Mesure en temps réel de la puissance active importée/exportée.
  - Répartition intelligente des surplus photovoltaïques vers une ou plusieurs charges.
  - Réduction de l’énergie injectée sur le réseau à 0 W.

- ⚙️ **Mesures de puissance multi-sources**
  - Lecture directe du **compteur Linky** via **prise TIC**.
  - Mesure par méthode **UxI**, **UxIx2**, ou **UxIx3** à l’aide de sondes de courant.
  - Support des capteurs externes via **MQTT**, **Shelly EM**, etc.

- 🔌 **Pilotage des charges**
  - Sorties pour  **relais statiques (SSR)**.
  - Pilotage par **Triac** avec découpe sinusoïdale (suivi de phase secteur).
  - Modes d’actionnement configurables : tout ou rien, proportionnel, sinusoïdal, multi-sinus.

- 🌐 **Interface Web intégrée**
  - Visualisation en temps réel de la puissance, de la tension, du courant, de l’état des sorties.
  - Configuration des seuils, horaires, priorités, et paramètres réseau.
  - Historique et graphiques accessibles via navigateur.
  - Page de résumé rapide sans graphiques ni navigation : ouvrir `/rapide` pour consulter les énergies du jour, les températures, l’état et l’ouverture équivalente des actions, et, avec la source Zendure, les puissances secteur/batterie et le niveau de batterie. Les actions peuvent aussi être forcées On/Off depuis cette page.

- 🖥️ **Affichage local (selon version)**
  - Écran couleur 320×240  en option affichant les mesures instantanées et l’état des charges.
  - Navigation par boutons tactiles.

- 💬 **Communication et intégration domotique**
  - Serveur Web HTTP intégré.
  - Serveur Telnet (port 23 ) intégré.
  - **MQTT** pour l’intégration dans Home Assistant, Domoticz, Jeedom, etc.
  - **OTA (Over-The-Air)** : mise à jour logicielle à distance via WiFi ou Ethernet.
  - Configuration via  page Web embarquée.

- 🔒 **Sécurité et fiabilité**
  - **Watchdog** matériel/logiciel pour redémarrage automatique en cas de blocage.


- 🧩 **Compatibilité matérielle**
  - ESP32 Wroom,  WT32-ETH01, ESP32-ETH01, etc.
  - Connexion **WiFi** ou **Ethernet (PHY_LAN8720)**.
  - Alimentation possible via PoE (selon module).

---

## 📊 Exemple d’interface Web

![Interface Web](https://f1atb.fr/wp-content/uploads/2024/06/Capture-decran-2024-06-01-081356.png)

---

## ⚙️ Configuration typique

| Élément | Fonction | Interface |
|----------|-----------|------------|
| ESP32 | Microcontrôleur principal | WiFi / Ethernet |
| Linky TIC | Mesure puissance réseau | UART |
| Capteur UxI | Mesure courant + tension | ADC |
| Chauffe-eau | Charge 1 | Triac 1 |
| Chauffage | Charge 2 | Relais 2 |
| Capteur DS18B20 | Température | 1-Wire |
| Serveur MQTT | Communication domotique | TCP/IP |

---

## Champs de puissance Zendure

| Champ | Signification |
|-------|---------------|
| `solarInputPower` | Puissance photovoltaïque totale en watts |
| `solarPower1` | Puissance du premier MPPT en watts |
| `solarPower2` | Puissance du deuxième MPPT en watts |
| `outputHomePower` | Puissance AC fournie à la maison en watts |
| `gridInputPower` | Puissance absorbée depuis le réseau par l'appareil |
| `packInputPower` | Puissance fournie par les batteries vers l'appareil |
| `outputPackPower` | Puissance envoyée vers les batteries pour les charger |

---

## 🔧 Installation

1. **Cloner le dépôt**
   ```bash
   git clone https://github.com/Gurvan99/Solar-Router-F1ATB_enphase.git
   cd Solar-Router-F1ATB_enphase
   git checkout optimise-enphase-envoy
   ```

---

## 🛠️ Compiler le firmware

Le dépôt est un sketch Arduino classique (fichiers `.ino`/`.h`/`.cpp` à la racine). Deux méthodes de compilation sont possibles.

### Assets web statiques (JS compressés en gzip)

Les gros fichiers Javascript statiques (page Accueil, Actions, Paramètres, Données brutes,
couleurs...) sont servis **pré-compressés en gzip** pour accélérer le premier chargement de la
page web (moins de données à transférer sur le WiFi). Leur source lisible est dans `web_assets/*.js`
(pas compilée directement), et un script Python génère à partir de là les en-têtes C réellement
inclus dans le sketch (`web_assets/generated/*_gz.h`, tableaux d'octets `PROGMEM`).

**Si vous modifiez un fichier sous `web_assets/*.js`**, il faut régénérer les en-têtes avant de
compiler :
```powershell
python tools/build_gzip_assets.py
```
Ce script ne nécessite que la bibliothèque standard Python (pas de dépendance à installer). Les
fichiers `web_assets/generated/*_gz.h` sont auto-générés (ne pas les éditer à la main) — pensez à
les committer après régénération, ils sont compilés tels quels par PlatformIO/Arduino IDE.
Les scripts Paramètres et Données brutes disposent aussi de variantes light générées à partir
des marqueurs `LIGHT_EXCLUDE` / `LIGHT_ONLY`, pour retirer le JavaScript dédié aux sources exclues
de `esp32dev-light` sans embarquer les scripts complets correspondants dans ce firmware.

### Option recommandée : PlatformIO (VS Code ou ligne de commande)

Un projet PlatformIO (`platformio.ini`) est fourni à la racine du dépôt, il compile directement les fichiers existants sans rien déplacer.

**Pré-requis (à faire une seule fois par PC) :**
1. **Python ≥ 3.10** (3.10, 3.11, 3.12, 3.13 ou 3.14). PlatformIO ne fonctionne pas avec Python 3.8/3.9.
2. Installer PlatformIO :
   ```powershell
   python -m pip install -U platformio
   ```
   (sous Windows, si plusieurs versions de Python sont installées, utiliser explicitement la bonne, ex. `py -3.13 -m pip install -U platformio`)
3. (Optionnel mais recommandé) Installer l'extension **PlatformIO IDE** dans VS Code, pour avoir la compilation/upload/monitor série intégrés à l'éditeur.

**Compiler :**
```powershell
cd Solar-Router-F1ATB_enphase
pio run              # compile le firmware (.pio/build/esp32dev/firmware.bin)
pio run -t upload    # compile + flashe l'ESP32 connecté en USB
pio device monitor    # ouvre le moniteur série
```

Une variante allégée est disponible en complément, sans modifier la cible complète :
```powershell
pio run -e esp32dev-light
pio run -e esp32dev-light -t upload
```
Elle conserve uniquement Zendure 3CT comme source de mesure (avec « Non définie » comme solution
de repli). Les routines des sources de mesure inutilisées et leurs principaux tampons sont exclus ;
le sélecteur ne propose que Zendure et « Non définie ». Si une configuration sauvegardée choisit
une autre source, le démarrage la remplace par « Non définie » et l'indique dans le journal.
Le profil complet `esp32dev` reste inchangé.

Cette variante vise aussi à réduire la RAM statique occupée par les tampons et états des sources
inutilisées. Le gain de mémoire libre réel dépend toutefois de la configuration et doit être vérifié
sur l'ESP32 ; la taille RAM affichée par le build ne garantit pas une hausse équivalente du heap
disponible à l'exécution.

Le build light définit aussi `ROUTEUR_NO_HISTOGRAMMES` : il retire les historiques et graphes Web/LCD
sur 10 min et 48 h, mais conserve l'historique annuel et les calculs d'énergie. Le build complet
`esp32dev` conserve les graphes.

#### Diagnostic de la lenteur Web (light uniquement)

Le profil normal reste sans instrumentation.
Les deux profils light utilisent les mêmes versions de bibliothèques, figées sur la référence
actuelle pour ne pas fausser la comparaison. `pio run` sans sélection ne construit pas le diagnostic.

Pour obtenir un firmware de diagnostic :

```powershell
pio run -e esp32dev-light-diagnostic
# Flasher seulement sur l'ESP32 choisi, en précisant son port :
pio run -e esp32dev-light-diagnostic -t upload --upload-port COMx
pio device monitor --port COMx --baud 115200
```

Le diagnostic ne change ni les paramètres sauvegardés, ni la cadence Zendure, ni le routage,
ni le watchdog. Il ajoute des compteurs de taille fixe et trois lignes série toutes les
30 secondes (`[Diagnostic light]`). Son coût mémoire est propre à ce profil ; comparer les
mesures au repos sur le **même** firmware, pas la RAM d'un build normal avec celle du diagnostic.
Le temps de journalisation est mesuré séparément dans l'étape `journal`.

Le GET `/ajax_diagnostic` expose un instantané JSON sans adresse IP, mot de passe ou token.
Si une clé d'accès est configurée, se connecter depuis la page Paramètres/Actions dans le même
navigateur avant de l'ouvrir ; un client sans le cookie correspondant reçoit HTTP 403.
L'endpoint et les compteurs sont absents du light normal et du build complet.

- `heap`, `heap_min`, `bloc_max` utilisent les mêmes capacités RAM interne/8 bits. Une baisse
  persistante de `heap` au repos suggère une rétention ; un `bloc_max` qui baisse malgré un
  `heap` stable suggère une fragmentation. Un minimum historique bas ne prouve pas une fuite.
  `heap_min_30s` et `bloc_min_30s` donnent les minima (échantillonnés toutes les 200 ms) de la
  dernière fenêtre de 30 s terminée : ils permettent de suivre l'évolution dans le temps.
- `etapes` donne, selon `colonnes`, le nombre d'appels, la dernière durée et le maximum en
  microsecondes, les dépassements de **100 ms**, puis l'uptime du pic et du dernier dépassement
  en millisecondes. Les maxima ne sont pas lissés et restent conservés jusqu'au reboot.
  Les durées se recouvrent : `web` englobe le handler ; `zendure` englobe ses phases.
- `erreurs` compte les erreurs déjà détectées par la lecture Zendure, les déconnexions Wi-Fi
  après l'initialisation du serveur et les connexions TLS reportées faute de mémoire
  (`memoire_tls`) ; `octets_3ct` et
  `octets_batterie` indiquent dernière taille reçue et maximum, en-têtes inclus.
- `services` permet de vérifier les options réelles ; les périodes PureControl sont des
  réglages, pas une preuve d'envoi (token, ID et mesures valides restent nécessaires).
  `mqtt_tls`, `mqtt_connecte`, `purecontrol_actif` et `pellets_actif` indiquent les sessions
  réseau en cours au moment du relevé.
  **Tempo RTE est encore appelé dans le light**, toutes les 30 secondes en mode Internet :
  même désactivé, il exécute des vérifications locales. Ses connexions HTTPS exigent
  « Affichage couleur Tempo RTE » et les conditions de consultation habituelles.
- `pile_libre` est la marge minimale de la pile de la tâche courante, en octets sur ESP32 ;
  `taches`, `wifi` (statut Arduino) et `rssi` complètent les relevés.

Pour reproduire sans surcharger le routeur, relever les logs après reboot puis lorsque toutes
les pages deviennent lentes, **sans onglet ni Telnet laissé ouvert** entre ces deux relevés.
Mesurer ensuite les URLs une par une depuis le même poste local :

```powershell
$ip = "IP_DE_L_ESP32"
curl.exe --max-time 15 -sS -o NUL -w "http=%{http_code} connexion=%{time_connect}s premier_octet=%{time_starttransfer}s total=%{time_total}s\n" "http://$ip/ajax_data"
```

Répéter pour `/ajax_diagnostic` (avec authentification si nécessaire), `/rapide`, `/` et `/MainJS2`.
HTTP 403 ne mesure pas la réponse du diagnostic ; vérifier le code HTTP. Tester l'historique
`/ajax_histo1an` séparément. Ne pas lancer de requêtes en parallèle ou de boucle de charge.
Conserver les instantanés JSON et les logs correspondants, sans communiquer de cookie ou secret.
La compilation et ces compteurs ne démontrent pas à eux seuls que la lenteur est corrigée :
la cause doit être corrélée aux relevés de l'ESP32 avant toute correction.

**⚠️ Si plusieurs versions de Python sont installées sur le PC** (ex. un ancien Python 3.8 à côté
d'un Python ≥3.10) : la commande `pio` du PATH peut être un raccourci généré par la mauvaise
version de Python et échouer avec `ERROR: Python version must be 3.10, 3.11, 3.12, 3.13, 3.14.` —
même si PlatformIO est bien installé par ailleurs pour une version compatible. Dans ce cas,
invoquer PlatformIO explicitement via la bonne version de Python :
```powershell
py -3.13 -m platformio run
py -3.13 -m platformio run -t upload
py -3.13 -m platformio device monitor
```

**Points d'attention repris dans `platformio.ini` :**
- Le projet utilise le fork **pioarduino** de la plateforme `espressif32` (et non celle officielle de PlatformIO), car celle-ci est bloquée sur un ancien core Arduino-ESP32 (2.0.17) incompatible avec ce projet, qui nécessite un core **≥ 3.0.1**. Le premier `pio run` télécharge ce fork ainsi que tout le toolchain ESP32 (~plusieurs centaines de Mo, connexion internet nécessaire, peut prendre plusieurs minutes).
- La table de partitions personnalisée (`partitions.csv`, déjà dans le dépôt) est utilisée via `board_build.partitions` — ne pas la remplacer par un schéma standard, sous peine de casser le Watchdog.
- Le fichier `OneWire.cpp`/`OneWire.h` du dépôt est une version **modifiée** (pas la bibliothèque officielle) : `lib_ignore = OneWire` + `-I.` dans `build_flags` garantissent que c'est bien cette version qui est utilisée, pas celle installée automatiquement par PlatformIO pour `DallasTemperature`.
- `board = esp32dev` est le réglage par défaut. À adapter si la carte cible est différente (ex. carte avec Ethernet type WT32-ETH01).

### Nouveau firmware minimal (en préparation)

Un sketch autonome est disponible dans [`firmware-minimal`](./firmware-minimal/README.md) :
Zendure pour le routage, quatre sorties relais/SSR, températures DS18B20,
horaires, batterie, historique, PureControl et OTA. Il se compile séparément
et ne remplace pas encore le sketch racine. La lecture Enphase est réservée à
une phase ultérieure, uniquement en télémétrie. Si l’ancien
`/parametres.json` est encore dans LittleFS, le premier démarrage tente d’en
importer les réglages compatibles; l’export complet reste téléchargeable dans
l’interface, les sorties restent désactivées et l’historique repart à zéro.
Voir les consignes de sauvegarde et de migration dans la documentation du
firmware minimal.

### Alternative : Arduino IDE

1. Installer l'[Arduino IDE](https://www.arduino.cc/en/software) (2.x recommandé).
2. Ajouter l'URL du gestionnaire de cartes ESP32 : `Fichier > Préférences > URL de gestionnaire de cartes` → `https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json`
3. Installer le core **esp32 (Espressif Systems) ≥ 3.0.1** via le gestionnaire de cartes.
4. Installer les bibliothèques manquantes via le gestionnaire de bibliothèques : `PubSubClient`, `DallasTemperature`, `ArduinoJson`, `UrlEncode`, `EthernetESP32`, `LovyanGFX`. (`OneWire` est fourni dans le dépôt, ne pas installer la version officielle en plus pour éviter un conflit de symboles.)
5. Ouvrir `Solar_Router_V17_25.ino`.
6. Sélectionner la carte ESP32 correspondant au matériel, puis dans `Outils > Partition Scheme`, sélectionner le schéma personnalisé issu de `partitions.csv` (**pas** un schéma standard, sinon le Watchdog est cassé).
7. Vérifier/Compiler (`Ctrl+R`), puis Téléverser (`Ctrl+U`).

### Ce qu'il faut refaire sur un nouveau PC

- Installer Git, un Python ≥ 3.10 (pour PlatformIO) ou l'Arduino IDE.
- Cloner le dépôt (voir ci-dessus).
- Reconfigurer l'identité Git locale si besoin (`git config user.name`/`user.email`) — non versionnée, propre à chaque poste.
- Le premier build PlatformIO retéléchargera toutes les dépendances (plateforme, toolchain, bibliothèques) : rien n'est committé dans `.pio/` (ignoré via `.gitignore`).
- Les fichiers de configuration Enphase (`PC_Tools/EnphaseMonitor/enphase_config.json`, `enphase_token_cache.json`) contiennent des secrets et **ne sont pas versionnés** : à recréer localement à partir de `enphase_config.example.json` si l'outil PC est utilisé sur ce nouveau poste.
- La configuration WiFi/MQTT/etc. du routeur lui-même n'est pas stockée dans le code : elle se fait depuis l'interface Web de l'ESP32 après le premier démarrage (ou via import/export JSON, voir menu Paramètres du routeur).

## Historique des versions

- **Puissance Zendure pour le routage (version firmware inchangée)** : `PwBattery` utilise désormais `packInputPower` ; si ce champ est absent ou invalide, sa contribution au routage est nulle et une erreur est journalisée. Le cumul « Conso solaire » reste basé sur `outputHomePower`.
- **Production solaire Zendure (version firmware inchangée)** : intégration de `solarInputPower` du SolarFlow pour afficher l'énergie produite depuis minuit dans le résumé rapide et ajouter la colonne CSV `Production solaire (Wh)`, arrondie en Wh. Le cumul est conservé lors d'un redémarrage contrôlé; la cellule reste vide avant une première mesure valide et les anciens CSV ne sont pas réécrits.
- **Conso solaire Zendure dans le CSV (version firmware inchangée)** : le nouvel en-tête `Conso solaire (Wh)` remplace `Batterie vers maison (Wh)` pour les prochaines écritures, sans réécrire les archives existantes. La valeur reste calculée à partir de `outputHomePower`, arrondie en Wh entiers et sauvegardée avec les énergies journalières; la cellule reste vide avant une mesure valide.
- **Lenteur Web après longue durée (version firmware inchangée)** : les relevés diagnostic montraient l'envoi des pages HTML bloqué 10 s (écriture TCP), le tas interne épuisé (minimum 64 octets, plus grand bloc 57 → 17 Ko) et `loop()` bloqué jusqu'à 121 s par la reconnexion MQTT. Corrections : négociation TLS bornée à 10 s (au lieu de 120 s) et connexion TCP à 5 s pour MQTT TLS et PureControl ; aucune nouvelle session TLS (~40 Ko chacune avec les tampons mbedTLS de 16 Ko) si la RAM interne libre est < 45 Ko ou le plus grand bloc < 18 Ko, l'envoi est reporté ; une seule session HTTPS PureControl (températures ou pellets) à la fois ; lecture Zendure 3CT/batterie arrêtée à la fin réelle de la réponse (Content-Length ou JSON complet) au lieu d'attendre ~1 s / 5 s la fermeture ; Zendure lu toutes les 2 s (au lieu d'environ 6,5 s auparavant à cause de cette attente). Calcul du surplus et routage inchangés.
- **Broker MQTT non configuré (version firmware inchangée)** : aucun appel MQTT n'est effectué si le nom d'hôte est vide et l'adresse IP de repli vaut `0.0.0.0`. Une configuration par nom d'hôte reste autorisée sans IP de repli.
- **Diagnostic Web light (version firmware inchangée)** : ajout du profil opt-in `esp32dev-light-diagnostic`, de métriques mémoire/durées/erreurs Zendure bornées et du GET authentifié `/ajax_diagnostic`. Le light normal et le build complet restent sans instrumentation ; aucun changement du routage ou des paramètres.
- **Historique pellets (version firmware inchangée)** : les fichiers mensuels contiennent la consommation journalière `Pellets consommes (kg)` et le total cumulatif lu sur le compteur `PQT`. L’accueil affiche également ce dernier total connu. `Record_Data()` lit `PQT` depuis le même boîtier et la même adresse IP configurée; le polling AJAX de l’accueil réutilise la valeur mémorisée et ne déclenche pas de lecture HTTP supplémentaire. La dernière valeur et le cumul journalier sont conservés dans LittleFS pour reprendre après un reboot; un delta récupéré est attribué au jour du dernier relevé sauvegardé et la ligne de ce jour est corrigée. La consommation journalière reste vide tant qu'aucun intervalle valide n'a été mesuré; le champ compteur reste vide si la lecture du jour échoue.
- **Pages Accueil et Rapide (version firmware inchangée)** : affichage de la puissance instantanée estimée par action, calculée depuis sa puissance nominale et son ouverture; un tiret indique qu'aucune puissance nominale n'est configurée.
- **Page d’accueil (version firmware inchangée)** : retrait des lignes de puissance apparente et d’énergie active totale; affichage, pour Zendure, de la puissance solaire et de la « Conso solaire », ainsi que de leurs cumuls du jour.
- **Correctifs (19/11/2026, version firmware inchangée)** : sauvegarde périodique des cumuls d'ouverture équivalente et restauration uniquement pour la journée opérationnelle correspondante; la frontière était initialement à 23 h 30 et est désormais alignée sur minuit (voir « Cumuls quotidiens des chauffe-eau »); correction du surcomptage de cette durée lorsque la boucle prend du retard.
- **Cumuls quotidiens des chauffe-eau (version firmware inchangée)** : ajout des colonnes `Wh Routage actions 0+1` et `Wh Force actions 0+1` aux fichiers mensuels. Chaque total additionne les Wh estimés des actions 0 et 1, calculés séparément avec leur puissance nominale propre et leurs heures équivalentes. La journée et la remise à zéro des cumuls d'ouverture sont alignées sur minuit; l'écriture du jour terminé précède la remise à zéro. Si une action a des heures cumulées sans puissance nominale configurée, le total correspondant reste vide.
- **CSV sans accents (version firmware inchangée)** : les nouveaux en-têtes et textes écrits dans les fichiers CSV mensuels sont translittérés en ASCII, y compris les noms configurables et les messages. Les anciens fichiers ne sont pas réécrits.
- **Build light (version firmware inchangée)** : exclusion des historiques et graphes 10 min/48 h de l'interface Web et de l'écran LCD, tout en conservant l'historique annuel et les traitements énergie.
- **PureControl (version firmware inchangée)** : la page dédiée configure le `client_id` et le `client_secret` OAuth (conservés dans la configuration LittleFS, qui n'est pas chiffrée), la période d'envoi et jusqu'à quatre correspondances entre canaux de température et IDs. Le firmware obtient un jeton auprès de `id.purecontrol.com` avec le flux `client_credentials`, le garde en RAM et le renouvelle avant son expiration d'environ 30 minutes; le secret n'est jamais renvoyé par l'API de configuration Web. La page locale utilise HTTP et les connexions HTTPS actuelles ne vérifient pas le certificat du serveur : ne configurez les identifiants que sur un réseau de confiance. Les mesures sont envoyées à l'API Time Series. La consommation de pellets est calculée par différence entre deux relevés cumulés `PQT`, avec IP, ID et période indépendants (30 minutes par défaut). La lecture HTTP est isolée dans `LecturePellets.ino`; le calcul, la construction du message et l'envoi partagé sont dans `EnvoiPureControl.ino`. Le premier relevé, toute baisse du compteur, un intervalle manqué ou un redémarrage réinitialisent la référence sans envoyer de valeur. Le mode réseau « Internet » est requis.
