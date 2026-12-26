# Calcul des frais de carburant

[简体中文](../readme.md) · [繁體中文](README.zh-TW.md) · [English](README.en.md) · [日本語](README.ja.md) · [한국어](README.ko.md) · **Français** · [Deutsch](README.de.md) · [Español](README.es.md) · [Русский](README.ru.md)

Cette application Windows calcule le **coût moyen par kilomètre** en divisant le coût total par la distance totale.

## Prise en main

1. À chaque importation, le code ou le nom de la devise dans l’en-tête du coût est prioritaire. Par exemple, `Distance,Coût (USD)` indique des dollars américains. Sinon, la langue de l’en-tête détermine la devise. Sans en-tête, la langue de Windows fait foi. Après importation, modifiez la devise du fichier via **CSV** en bas à gauche. Changer de langue conserve ce choix.
2. Cliquez sur **Importer**. Le tableau affiche les trajets et le récapitulatif indique la moyenne, les totaux et le nombre d’entrées. **Dossier** permet de retrouver le fichier.
3. Faites glisser le séparateur de l’en-tête pour ajuster les colonnes. Chacune occupe au moins 25 % de la largeur.

```csv
Distance,Coût
120.5,80.00
95.3,65.50
```

Avec l’euro comme devise source et devise d’affichage, le total est de **215,8 km et 145,50 EUR**, soit **0,67 EUR/km**.

**Mentions à exclure** — `inexact` · `annulé` · `erreur` · `invalide`

Les en-têtes et les notes des neuf langues sont reconnus quelle que soit la langue de l’interface. Ajoutez une note entre parenthèses après la distance ou le coût. Une mention d’exclusion prime sur une note informative. Sur les sept lignes du fichier de test, deux sont importées, quatre sont signalées comme non valides et une contient une note ambiguë. [CSV de test](../tests/fixtures/annotations-fr.csv)

## Arrondi et chiffres significatifs

- Les montants, le coût total et le coût par kilomètre sont arrondis à l’unité pour le JPY et le KRW, à deux décimales pour les autres devises prises en charge. Les demis sont arrondis vers le haut. Aucune limite de chiffres significatifs ne s’applique aux montants. Exemple en euros : `123456.785 → 123 456,79`.
- En dessous de 100 000 km, la distance d’un trajet et la distance totale conservent leur valeur exacte. Les zéros finaux inutiles sont supprimés et les décimales périodiques s’affichent sous forme de fractions.
- À partir de 100 000 km, la distance s’affiche en notation scientifique avec quatre chiffres significatifs. Exemples : `100000 → 1,000×10⁵`, `123456 → 1,235×10⁵`.

Les conversions et les totaux utilisent les valeurs avant arrondi. À partir d’un million après conversion, les montants sont abrégés avec deux décimales au maximum. `≈` indique un arrondi, par exemple `≈123,46 M`. Au-delà des unités disponibles, la notation scientifique prend le relais. Seul l’affichage change.

Les mots d’exclusion ignorent la casse et la largeur des caractères. `ＩＮＶＡＬＩＤ` et `ＩnＶＡＬＩＤ` excluent la ligne.

[amounts-compact.csv](../tests/fixtures/amounts-compact.csv) · [annotations-width.csv](../tests/fixtures/annotations-width.csv)

## Langue, devises et thème

La langue suit Windows par défaut, avec l’anglais comme solution de repli. Dans le menu en haut à droite, décochez séparément les deux options actives par défaut pour conserver l’unité ou la devise du CSV. Les langues autres que l’anglais utilisent les kilomètres. Les totaux et le coût par unité suivent ce choix (1 mi = 1,609344 km).

**Unité source**. L’unité indiquée dans l’en-tête de la colonne de distance est prioritaire, par exemple `Distance (miles),Coût`. Les noms, `mi` et `km` sont reconnus sans distinction de casse ni de largeur. Sans unité, la langue et la région déterminent la distance. Sans en-tête, la langue de Windows décide. Le menu **CSV** en bas à gauche permet de corriger séparément l’unité et la devise. Ce choix persiste lors du changement de langue et se réinitialise à chaque importation, sans modifier le fichier.

La région Windows fournit les valeurs par défaut pour l’interface anglaise, les en-têtes anglais et les fichiers sans en-tête sur un système anglais. Chaque indication explicite de devise ou d’unité reste prioritaire.

NZ → NZD · km / SG → SGD · km / IN → INR · km / GB → GBP · mi / CA → CAD · km / AU → AUD · km / IE → EUR · km / HK → HKD · km / US & autres régions → USD · mi

fr-CA → CAD · fr-CH / de-CH → CHF · es-MX → MXN · zh-HK → HKD · zh-MO → MOP（km）

[distance-miles-zh.csv](../tests/fixtures/distance-miles-zh.csv) · [distance-km-en.csv](../tests/fixtures/distance-km-en.csv) · [distance-implicit-en.csv](../tests/fixtures/distance-implicit-en.csv) · [distance-no-header.csv](../tests/fixtures/distance-no-header.csv) · [`mileage(km),amount(cny)`](../tests/fixtures/distance-km-cny.csv)

### Glisser-déposer, nombres et valeurs exactes

Déposez un CSV à la fois. Les en-têtes mixtes comme `Mileage(km),金额` sont acceptés. Une unité ou une devise inconnue ou contradictoire interrompt l’importation sans effacer les données. Survolez une cellule ou le récapitulatif pour voir les valeurs non arrondies dans les unités choisies. Les décimales périodiques sont affichées sous forme de fractions.

Les nombres acceptent le point et la virgule des deux largeurs, les espaces, les apostrophes et les groupes de trois ou quatre chiffres ou de type indien. Les expressions utilisent le point sans groupement. Placez les champs contenant le séparateur entre guillemets, comme `"1 234,56","78,90"`, ou utilisez `123,45;67,89`.

Pour interpréter `1,234`, l’application examine toutes les lignes valides de la même colonne, puis l’autre colonne, puis la langue et la région de l’en-tête. Les lignes suivantes comptent aussi. Seul, un en-tête anglais américain donne `1234` et un en-tête français `1.234`.

`1，2345.00` vaut `12345`. Dans notre essai Excel avec le point décimal et la virgule entre colonnes, cette forme, `"1,2345.00"` et `12345.00` ont été lues comme des nombres. Pour échanger des fichiers, préférez `12345.00` sans groupement.

- [numbers-four-digit.csv](../tests/fixtures/numbers-four-digit.csv) · [numbers-header-en.csv](../tests/fixtures/numbers-header-en.csv) · [numbers-header-fr.csv](../tests/fixtures/numbers-header-fr.csv)
- [numbers-later.csv](../tests/fixtures/numbers-later.csv) · [numbers-columns.csv](../tests/fixtures/numbers-columns.csv) · [numbers-conflict.csv](../tests/fixtures/numbers-conflict.csv) · [numbers-unknown.csv](../tests/fixtures/numbers-unknown.csv)

Excel suit les paramètres régionaux. Une virgule pleine chasse ou un séparateur décimal différent peut donner du texte. En cas de découpage incorrect, choisissez le séparateur et la région dans Données → À partir d’un fichier texte/CSV.

**Exemples et cas de rejet**

- [regional-excel.csv](../tests/fixtures/regional-excel.csv) · [regional-de.csv](../tests/fixtures/regional-de.csv) · [regional-fr.csv](../tests/fixtures/regional-fr.csv) · [regional-fullwidth.csv](../tests/fixtures/regional-fullwidth.csv)
- [regional-groups.csv](../tests/fixtures/regional-groups.csv) · [regional-ambiguous.csv](../tests/fixtures/regional-ambiguous.csv) · [regional-mixed.csv](../tests/fixtures/regional-mixed.csv) · [regional-macao.csv](../tests/fixtures/regional-macao.csv)
- [hover-exact.csv](../tests/fixtures/hover-exact.csv) · [invalid-unit.csv](../tests/fixtures/invalid-unit.csv) · [invalid-currency.csv](../tests/fixtures/invalid-currency.csv) · [conflict-units.csv](../tests/fixtures/conflict-units.csv)

L’icône en bas à droite alterne entre système, clair et sombre. La langue, le thème et les deux options sont mémorisés.

### Périodes, alias et export

Ouvrez l’aperçu CSV en bas à gauche. Le seuil en km est un entier positif, par défaut 2 000. Le compteur relie les relevés par défaut. En cas de reprise après une omission, le relevé valide suivant du véhicule sert de base sans frais. Si la rupture est indéterminée, l’importation s’arrête.

Après confirmation, le compte Windows conserve le seuil, la règle de reprise et les alias en clair entre fichiers. Videz les alias et confirmez pour les supprimer. Alias=nom s’applique avant dédoublonnage et calcul, sans distinction de casse ou de largeur. Sélectionnez plusieurs véhicules et une période inclusive puis actualisez l’aperçu. À vide, toutes les dates sont incluses. Les filtres sont réinitialisés au changement de fichier.

`2025` · `2025-Q1` · `2025-03` · `2025-03-01` · `2025-03-01..2025-03-15`

`🚗🟰CarA；ＡＢＣ－１２３＝CarA`

Par défaut, tout est imputé à la date de fin. L’estimation répartit distance et coût du lendemain du relevé précédent ou de la Date de début (📅▶) à la date de fin incluse. Si le début manque ou coïncide avec la fin, tout revient au dernier jour. Le taux historique et les alertes sur la distance attribuée se fondent sur la date de fin.

Le CSV UTF-8 avec BOM comprend lignes originales, conversions, sources des taux, alertes et totaux. Le mode privé retire plaques, noms, alias, notes d’origine et lignes brutes. Dates, heures et numéros de ligne restent visibles. Le mode numérique cumulable ne contient que les données retenues, avec unités et devises séparées, point décimal et environ 15 chiffres significatifs pour les décimales périodiques.

#### [Exemple à cheval sur deux années](../tests/fixtures/share-days.csv) · km / CNY

Choisissez le mode compteur et `2025-01`. Le compteur passe de 100 à 500 km (400 km et 200 CNY). Un autre trajet le même jour ajoute 20 km et 10 CNY. Selon la date de fin, janvier totalise 420 km et 210 CNY. L’estimation journalière retient les trois quarts du premier trajet et tout le second, soit **320 km et 160 CNY**.

Après importation, ouvrez **CSV → Exporter en CSV**. Utilisez le rapport standard pour vérifier les lignes originales ou le mode numérique pour un tableur. Le mode privé peut s’y ajouter. Additionnez les colonnes calculées, car les colonnes sources conservent les relevés et montants complets.

[days](../tests/fixtures/share-days.csv) · [filter](../tests/fixtures/share-filter.csv) · [languages](../tests/fixtures/share-languages.csv) · [leap](../tests/fixtures/share-leap.csv) · [numbers](../tests/fixtures/share-numbers.csv) · [prefs](../tests/fixtures/share-prefs.csv) · [privacy](../tests/fixtures/share-privacy.csv)

[aliases](../tests/fixtures/view-aliases.csv) · [export](../tests/fixtures/view-export.csv) · [gap](../tests/fixtures/view-gap.csv) · [languages](../tests/fixtures/view-languages.csv) · [limits](../tests/fixtures/view-limits.csv) · [period](../tests/fixtures/view-period.csv)

### Horodatage et unités mixtes

`Date et heure,Véhicule,Distance,Unité,Coût,Devise` · `📅🕒,🚙,🛣️,📏,💰,💱`

 `2025-01-01 08:30:00` · `2025-01-01T08:30:00+08:00` · `2025-01-01 08:30 PM`

AM/PM, matin et après-midi sont acceptés. Avec fuseau, le tri suit les instants et le taux dépend de la date locale. Ne mélangez pas les relevés avec et sans fuseau. Un avertissement apparaît à partir du seuil choisi par véhicule et par jour (par ligne sans date) et en cas de relevé ignoré. Les lignes valides sont conservées.

Utilisez km ou mi et des codes monétaires ISO. Les distances mixtes sont converties en km. Réinitialisez le compteur si son unité change. Les devises différentes sont additionnées après conversion uniquement. Le menu CSV en bas à gauche indique les dates et octets en cache et permet d’actualiser ou d’effacer après confirmation. Un échec conserve les anciens taux. L’effacement réactive le taux actuel.

[cache](../tests/fixtures/time-cache.csv) · [far](../tests/fixtures/time-far.csv) · [gap](../tests/fixtures/time-gap.csv) · [iso](../tests/fixtures/time-iso.csv) · [languages](../tests/fixtures/time-languages.csv) · [swap](../tests/fixtures/time-swap.csv) · [twelve](../tests/fixtures/time-twelve.csv) · [units](../tests/fixtures/time-units.csv)

### Dates, véhicules et remarques

`Date,Heure,Véhicule,Distance,Coût,Remise à zéro,Remarque` · `📅,🕒,🚙,🛣️,💰,🔄,📝`

Les titres acceptent neuf langues, diverses casses et largeurs et des icônes courantes. Utilisez YYYY-MM-DD et HH:MM ou HH:MM:SS. En cas de doute, choisissez jour ou mois en premier. Les relevés sont triés par date et heure par véhicule. Oui, 1 ou 🔄 marque un nouveau départ sans frais. Les doublons tiennent compte du véhicule, de la date, de l’heure, de la distance, du coût et de la remise à zéro. Les mots d’exclusion ou ❌, 🚫, ❎ en remarque excluent la ligne.

Le menu CSV en bas à gauche affiche le nombre, la distance, le coût total et unitaire par véhicule. Le taux actuel est utilisé par défaut. Le mode historique conserve date, taux de Currency API et source par utilisateur Windows pour un usage hors ligne après redémarrage. Consultez la ligne, le taux et la source après conversion. Si une date ou un taux manque, tout reste en devise initiale. Réactivez pour réessayer.

[archive](../tests/fixtures/log-archive.csv) · [clock](../tests/fixtures/log-clock.csv) · [dates](../tests/fixtures/log-dates.csv) · [fleet](../tests/fixtures/log-fleet.csv) · [invalid](../tests/fixtures/log-invalid.csv) · [languages](../tests/fixtures/log-languages.csv) · [reset](../tests/fixtures/log-reset.csv)

[fleet](../tests/fixtures/trip-fleet.csv) · [history](../tests/fixtures/trip-history.csv) · [invalid](../tests/fixtures/trip-invalid.csv) · [match](../tests/fixtures/trip-match.csv) · [mixed](../tests/fixtures/trip-mixed.csv) · [notes](../tests/fixtures/trip-notes.csv)

### Colonnes et compteur

Les colonnes distance et coût sont reconnues dans les neuf langues dans les deux ordres, avec casse et largeur variables et icônes courantes. Les colonnes supplémentaires non reconnues sont ignorées. Sans en-tête, fournissez deux colonnes dans cet ordre. Les déclarations sep doivent concorder. Confirmez les symboles monétaires ambigus.

Le menu CSV en bas à gauche ouvre l’aperçu et permet de détecter ou choisir l’encodage. Les gros fichiers sont traités en arrière-plan avec possibilité d’annulation. À distance et coût identiques, gardez toutes les lignes ou seulement la première.

Par défaut, la distance est celle du trajet. En mode compteur, le premier relevé valide sert de base sans frais. Chaque coût suivant correspond à la différence avec le relevé valide précédent. Les valeurs doivent augmenter.

UTF-8 · UTF-16 BOM · GBK · Big5 · Shift-JIS · CP949 · Windows-1252 · Windows-1251

 `💰ＡｍＯＵＮＴ（ＣＮＹ），🚗ＭiＬＥＡＧＥ（Ｋｍ）`

[dollar](../tests/fixtures/smart-dollar.csv) · [duplicate-header](../tests/fixtures/smart-duplicate-header.csv) · [duplicates](../tests/fixtures/smart-duplicates.csv) · [extras](../tests/fixtures/smart-extras.csv) · [joined](../tests/fixtures/smart-joined.csv) · [languages](../tests/fixtures/smart-languages.csv) · [legacy-fr](../tests/fixtures/smart-legacy-fr.csv) · [legacy-ja](../tests/fixtures/smart-legacy-ja.csv) · [legacy-ko](../tests/fixtures/smart-legacy-ko.csv) · [legacy-ru](../tests/fixtures/smart-legacy-ru.csv) · [legacy-zh](../tests/fixtures/smart-legacy-zh.csv) · [odometer](../tests/fixtures/smart-odometer.csv) · [progress](../tests/fixtures/smart-progress.csv) · [reverse](../tests/fixtures/smart-reverse.csv) · [rollback](../tests/fixtures/smart-rollback.csv) · [sep-conflict](../tests/fixtures/smart-sep-conflict.csv) · [symbol](../tests/fixtures/smart-symbol.csv)

### Séparateurs et aperçu CSV

La première ligne non vide accepte `sep=;`. La casse et la largeur des lettres et du signe égal sont libres. Le séparateur doit correspondre exactement. Sans déclaration, la détection est automatique. Vérifiez les champs marqués d’un ? dans l’aperçu. Le menu CSV en bas à gauche permet de relire le texte initial avec des règles de décimales et de groupement par colonne. Annuler conserve les données précédentes.

Les en-têtes équivalents sont ignorés. Un conflit de séparateur d’en-tête, d’unité ou de devise arrête l’importation. Les champs multilignes sont ignorés. Après un guillemet non fermé, l’application tente de récupérer les lignes suivantes. Les erreurs indiquent la ligne, le texte original et la cause, par pages de 50.

La mantisse ne comporte aucun groupement. `1.234e3` et `1,234×10³` valent 1234 et `=1.234` vaut 1,234. Les montants positifs arrondis à zéro s’affichent sous la forme `<0,01` ou `<1` sans modifier leur valeur.

L’application accepte `=`, `＝`, `﹦` et `🟰` dans les déclarations et les formules. En test local, Excel a lu `sep🟰;` comme une ligne de données. [review-sep-emoji.csv](../tests/fixtures/review-sep-emoji.csv)

Lors d’un essai local avec Excel 16, `sep=;`, `SEP=;` et `SeP=;` ont séparé les colonnes mais altéré les caractères chinois. Les caractères pleine chasse peuvent empêcher la détection. Si le séparateur local est la virgule, utilisez UTF-8 avec BOM et des virgules ASCII sans déclaration.

- **Exemple pour Excel**  [review-sep-none.csv](../tests/fixtures/review-sep-none.csv)
- **Tests d’importation**  [review-scientific.csv](../tests/fixtures/review-scientific.csv) · [review-columns.csv](../tests/fixtures/review-columns.csv) · [review-repeated.csv](../tests/fixtures/review-repeated.csv) · [review-conflict.csv](../tests/fixtures/review-conflict.csv) · [review-quote.csv](../tests/fixtures/review-quote.csv) · [review-formats.csv](../tests/fixtures/review-formats.csv) · [review-errors.csv](../tests/fixtures/review-errors.csv) · [review-tiny.csv](../tests/fixtures/review-tiny.csv) · [review-multiline.csv](../tests/fixtures/review-multiline.csv)
- **Compatibilité Excel**  [review-sep.csv](../tests/fixtures/review-sep.csv) · [review-sep-wide.csv](../tests/fixtures/review-sep-wide.csv) · [review-sep-mixed.csv](../tests/fixtures/review-sep-mixed.csv) · [review-sep-upper.csv](../tests/fixtures/review-sep-upper.csv) · [review-sep-case.csv](../tests/fixtures/review-sep-case.csv) · [review-sep-equals.csv](../tests/fixtures/review-sep-equals.csv) · [review-sep-letters.csv](../tests/fixtures/review-sep-letters.csv) · [review-sep-symbol.csv](../tests/fixtures/review-sep-symbol.csv) · [review-sep-none-semi.csv](../tests/fixtures/review-sep-none-semi.csv) · [review-sep-lower.csv](../tests/fixtures/review-sep-lower.csv)

简体中文 → CNY · 繁體中文 → TWD / HKD / MOP · English → USD / GBP / CAD / AUD / EUR / HKD / NZD / SGD / INR · 日本語 → JPY · 한국어 → KRW · Français → EUR / CAD / CHF · Deutsch → EUR / CHF · Español → EUR / MXN · Русский → RUB

Devises source supplémentaires disponibles : HKD, GBP, CAD, AUD, CHF et MXN. Si [ExchangeRate-API](https://www.exchangerate-api.com/docs/free) échoue, dépasse le délai ou renvoie des données invalides, l’application consulte [Currency API](https://github.com/fawazahmed0/exchange-api) via le miroir [npmmirror](https://npmmirror.com/) en Chine continentale. Chaque requête HTTPS en arrière-plan est limitée à 8 secondes. Aucun navigateur ne s’ouvre et le chemin et le contenu du fichier restent locaux.

Hors ligne ou si les deux sources échouent, le cache est prioritaire. À défaut, les **taux indicatifs intégrés du 2026-12-25** couvrent les 17 devises sans modifier le cache. La source et la date figurent en bas. La mise à jour reprend à la reconnexion.

## Format CSV

Chaque ligne contient une distance positive en km ou en miles et un montant positif ou nul. L’en-tête `Distance,Coût` est facultatif. Utilisez un séparateur unique dans le fichier : virgule, point-virgule, tabulation, virgule ou point-virgule pleine chasse.

Les formats UTF-8, UTF-16 avec BOM et GBK sont acceptés. Limites de 64 Mo et 100 000 entrées valides. Les expressions, fractions et exposants sont acceptés. La précision des calculs récapitulatifs est limitée à 4 096 chiffres. Les lignes incorrectes ou ambiguës sont ignorées et signalées. Un échec conserve les données précédentes. [Règles détaillées](README.en.md#csv-reference) · [Exemple](../test.csv)

## Compilation et tests

Ouvrez [fuel-calc.sln](../fuel-calc.sln) dans Visual Studio avec les outils de développement de bureau C++, MSVC v145 et le SDK Windows incluant C++/WinRT. Depuis la racine du dépôt, exécutez ces commandes dans l’invite de commandes développeur.

```cmd
msbuild fuel-calc.sln /p:Configuration=Release /p:Platform=x64
x64\Release\fuel-calc.exe
fuel-calc\Release\CsvTests\csv_import_tests.exe
```

Debug et Release prennent en charge x86 et x64. Un échec de test produit un code de sortie non nul.

## Pistes d’amélioration (non disponibles actuellement)

- Séparer les alias par fichier ou parc pour éviter les regroupements involontaires.
- Exporter uniquement les totaux mensuels sans horodatages individuels ni numéros de ligne.
- Exporter en `.xlsx` avec des types de cellules distincts pour les nombres et les identifiants longs.
- Répartir par heure ou par minute si les deux horaires sont connus.
- Réinitialiser, importer et exporter les préférences personnelles.

## Licence

Vous pouvez utiliser, modifier et distribuer ce programme librement.
