# Exécutable `fem3d-cli`

Interface du moteur pour un logiciel appelant. TSA le lance dans un **processus séparé** (ADR-080 de TSA) :

- une erreur du moteur, même un arrêt brutal, ne ferme pas le logiciel appelant ni ne lui fait perdre son modèle ;
- le moteur et le logiciel se compilent chacun de leur côté : un moteur en cours de modification ne bloque jamais la
  compilation de TSA ;
- le contrat se limite à deux formats de fichier versionnés, sans en-tête C++ partagé ni compilateur commun.

```text
fem3d-cli <modèle.json> <résultats.json>    # « tsa-fem3d-model/1 » → « tsa-fem3d-results/1 »
fem3d-cli --version                         # version du moteur et des formats, une par ligne
```

`--version` écrit par exemple :

```text
TSA Fem3D 0.3.0
model: tsa-fem3d-model/1
results: tsa-fem3d-results/1
error: tsa-fem3d-error/1
```

| Code de sortie | Sens |
|---:|---|
| 0 | calcul fait, résultats écrits |
| 1 | usage (arguments) |
| 2 | modèle invalide (format, donnée refusée, référence inconnue, géométrie dégénérée) |
| 3 | mécanisme : structure instable ou aucun degré de liberté libre |
| 4 | lecture ou écriture de fichier |
| 5 | erreur interne |

En cas d'échec (2 à 5), le fichier de résultats contient, s'il peut être écrit :

```json
{ "format": "tsa-fem3d-error/1", "engine": "TSA Fem3D 0.3.0", "code": "Mechanism", "message": "…" }
```

`code` reprend `ErrorCode` (`InvalidInput`, `UnknownReference`, `DuplicateId`, `DegenerateGeometry`, `Mechanism`,
`NoFreeDof`, `IoError`, ou `Internal`). Le message est aussi écrit sur la sortie d'erreur. Un arrêt sans fichier de
résultats ni d'erreur (plantage) est détecté par l'appelant au code de sortie.

Compilation : la cible `fem3d-cli` est construite par défaut (`FEM3D_BUILD_CLI`, ON), sans les tests.
Installation : `cmake --install <build> --prefix <dossier>` place `bin/fem3d-cli(.exe)`.
