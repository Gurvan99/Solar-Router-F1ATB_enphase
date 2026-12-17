// Page de configuration de l'envoi vers PureControl
const char *PureControlHtml = R"====(
<!doctype html>
<html lang="fr">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <link rel="stylesheet" href="commun.css">
  <title>PureControl</title>
  <style>
    .pc-zone { max-width: 760px; margin: 16px auto; padding: 14px; border: 1px solid grey; border-radius: 10px; }
    .pc-ligne { display: flex; flex-wrap: wrap; align-items: center; gap: 10px; margin: 12px 0; }
    .pc-ligne label { flex: 1 1 260px; }
    .pc-ligne input, .pc-ligne select { flex: 1 1 180px; min-height: 32px; font-size: 16px; }
    .pc-ligne input[type="checkbox"] { flex: 0 0 auto; min-height: auto; }
    .pc-action { text-align: center; margin: 18px; }
    #pcStatus { text-align: center; min-height: 24px; }
  </style>
  <script src="/ParaCommunJS" defer></script>
</head>
<body onload="SetHautBas(); ChargerPureControl();">
  <div id="lesOnglets"></div>
  <h2>Envoi des mesures vers PureControl</h2>
  <div class="pc-zone">
    <div class="pc-ligne">
      <label for="pcClientId">Client ID :</label>
      <input id="pcClientId" type="text" maxlength="128" autocomplete="off">
    </div>
    <div class="pc-ligne">
      <label for="pcClientSecret">Client secret :</label>
      <input id="pcClientSecret" type="password" maxlength="256" autocomplete="new-password">
    </div>
    <p id="pcSecretHint">Le secret enregistré n’est jamais affiché. Laissez ce champ vide pour le conserver.</p>
    <div class="pc-ligne">
      <label for="pcClearCredentials">Effacer les identifiants PureControl enregistrés :</label>
      <input id="pcClearCredentials" type="checkbox">
    </div>
    <p>Le jeton d’accès OAuth (valide environ 30 minutes) est obtenu et renouvelé automatiquement.</p>
    <p>La page locale utilise HTTP, LittleFS n’est pas chiffré et les certificats TLS PureControl ne sont pas vérifiés. Utilisez uniquement sur un réseau de confiance.</p>
    <div class="pc-ligne">
      <label for="pcPeriode">Période d'envoi (minutes, 0 = désactivé) :</label>
      <input id="pcPeriode" type="number" min="0" max="1440" step="1" value="1">
    </div>
  </div>
  <div class="pc-zone">
    <strong>Valeurs à envoyer</strong>
    <p>Associez chaque ID PureControl à un canal de température du routeur. Les deux premiers éléments sont préconfigurés sur les canaux 0 et 1.</p>
    <div id="pcElements"></div>
  </div>
  <div class="pc-zone">
    <strong>Consommation de pellets</strong>
    <p>La consommation envoyée est la différence entre deux relevés du total cumulatif PQT, dans la même unité. Le premier relevé, ainsi qu'un relevé après redémarrage, remise à zéro ou intervalle manqué, sert uniquement de référence.</p>
    <div class="pc-ligne">
      <label for="pcPelletIP">Adresse IP du boîtier pellets :</label>
      <input id="pcPelletIP" type="text" inputmode="decimal" maxlength="15" placeholder="192.168.0.11">
    </div>
    <div class="pc-ligne">
      <label for="pcPelletId">ID PureControl pour la consommation :</label>
      <input id="pcPelletId" type="text" inputmode="numeric" maxlength="10" placeholder="ex. 123456">
    </div>
    <div class="pc-ligne">
      <label for="pcPelletPeriode">Période d'envoi pellets (minutes, 0 = désactivé) :</label>
      <input id="pcPelletPeriode" type="number" min="0" max="1440" step="1" value="30">
    </div>
  </div>
  <div class="pc-action">
    <button class="bouton" type="button" onclick="EnregistrerPureControl()">Sauvegarder</button>
  </div>
  <div id="pcStatus" role="status"></div>
  <div id="pied"></div>
  <script>
    const PC_NB_ELEMENTS = 4;

    function AfficherEtatPureControl(message, erreur) {
      const statut = document.getElementById("pcStatus");
      statut.textContent = message;
      statut.style.color = erreur ? "red" : "inherit";
    }

    function CreerElementsPureControl(nomsCanaux, elements) {
      const conteneur = document.getElementById("pcElements");
      conteneur.textContent = "";
      for (let i = 0; i < PC_NB_ELEMENTS; i++) {
        const element = elements[i] || { canal: i < 2 ? i : -1, id: "" };
        const ligne = document.createElement("div");
        ligne.className = "pc-ligne";

        const labelCanal = document.createElement("label");
        labelCanal.textContent = "Élément " + (i + 1) + " — canal température :";
        const select = document.createElement("select");
        select.id = "pcCanal" + i;
        const aucun = document.createElement("option");
        aucun.value = "-1";
        aucun.textContent = "Non utilisé";
        select.appendChild(aucun);
        for (let canal = 0; canal < 4; canal++) {
          const option = document.createElement("option");
          option.value = String(canal);
          option.textContent = "Canal " + canal + (nomsCanaux[canal] ? " — " + nomsCanaux[canal] : "");
          select.appendChild(option);
        }
        select.value = String(element.canal);
        labelCanal.htmlFor = select.id;

        const labelId = document.createElement("label");
        labelId.htmlFor = "pcId" + i;
        labelId.textContent = "ID PureControl :";
        const inputId = document.createElement("input");
        inputId.id = "pcId" + i;
        inputId.type = "text";
        inputId.inputMode = "numeric";
        inputId.maxLength = 10;
        inputId.placeholder = "ex. 123456";
        inputId.value = element.id || "";
        select.addEventListener("change", function () {
          if (select.value === "-1") inputId.value = "";
        });

        ligne.append(labelCanal, select, labelId, inputId);
        conteneur.appendChild(ligne);
      }
    }

    async function ChargerPureControl() {
      try {
        const reponse = await fetch("/PureControlConfig", { cache: "no-store" });
        if (!reponse.ok) throw new Error("Erreur HTTP " + reponse.status);
        const config = await reponse.json();
        document.getElementById("pcClientId").value = config.clientId || "";
        document.getElementById("pcClientSecret").value = "";
        document.getElementById("pcSecretHint").textContent = config.clientSecretConfigured
          ? "Un secret est déjà enregistré. Laissez ce champ vide pour le conserver."
          : "Saisissez le secret fourni par PureControl.";
        document.getElementById("pcClearCredentials").checked = false;
        document.getElementById("pcPeriode").value = config.periodeMinutes;
        document.getElementById("pcPelletIP").value = config.pelletIP || "192.168.0.11";
        document.getElementById("pcPelletId").value = config.pelletId || "";
        document.getElementById("pcPelletPeriode").value = config.pelletPeriodeMinutes ?? 30;
        CreerElementsPureControl(config.nomsCanaux || [], config.elements || []);
      } catch (erreur) {
        CreerElementsPureControl([], []);
        AfficherEtatPureControl("Impossible de charger la configuration : " + erreur.message, true);
      }
    }

    async function EnregistrerPureControl() {
      const clientId = document.getElementById("pcClientId").value.trim();
      const clientSecret = document.getElementById("pcClientSecret").value;
      const clearCredentials = document.getElementById("pcClearCredentials").checked;
      const periodeMinutes = Number(document.getElementById("pcPeriode").value);
      const pelletIP = document.getElementById("pcPelletIP").value.trim();
      const pelletId = document.getElementById("pcPelletId").value.trim();
      const pelletPeriodeMinutes = Number(document.getElementById("pcPelletPeriode").value);
      const elements = [];
      for (let i = 0; i < PC_NB_ELEMENTS; i++) {
        elements.push({
          canal: Number(document.getElementById("pcCanal" + i).value),
          id: document.getElementById("pcId" + i).value.trim()
        });
      }

      try {
        const reponse = await fetch("/PureControlConfig", {
          method: "POST",
          headers: { "Content-Type": "application/json" },
          body: JSON.stringify({
            clientId,
            clientSecret,
            clearCredentials,
            periodeMinutes,
            elements,
            pelletIP,
            pelletId,
            pelletPeriodeMinutes
          })
        });
        const message = await reponse.text();
        if (!reponse.ok) throw new Error(message || ("Erreur HTTP " + reponse.status));
        AfficherEtatPureControl("Configuration PureControl sauvegardée.", false);
        await ChargerPureControl();
      } catch (erreur) {
        AfficherEtatPureControl("Échec de la sauvegarde : " + erreur.message, true);
      }
    }
  </script>
</body>
</html>
)====";
