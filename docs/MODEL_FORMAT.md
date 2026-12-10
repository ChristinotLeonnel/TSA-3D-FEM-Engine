# Format du modèle « tsa-fem3d-model/1 »

Fichier JSON UTF-8 lu par `fem3d-cli` (`include/Fem3D/IO/ModelJsonReader.h`). Avec
[« tsa-fem3d-results/1 »](RESULTS_FORMAT.md), c'est l'unique interface entre le moteur et un logiciel appelant (TSA) :
aucun en-tête C++ du moteur n'est partagé. Toute évolution incompatible change le numéro de version du format ; un champ
facultatif peut s'ajouter sans le changer. Les noms des champs reprennent ceux du format des résultats.

```text
{
  "format": "tsa-fem3d-model/1",
  "project": "…",                                        // facultatif, recopié dans les résultats
  "units": { "force": "kN", "length": "m" },             // facultatif ; seules ces unités sont acceptées
  "options": { "stationsPerElement": 11 },               // facultatif, ≥ 2 (extrémités comprises)
  "materials": [ { "name": "S", "E": 210e6, "G": 81e6 } ],                    // kN/m²
  "sections":  [ { "name": "R", "A": …, "Iy": …, "Iz": …, "J": …,            // m², m⁴
                   "Asy": …, "Asz": …, "yExtreme": …, "zExtreme": …, "Wt": … } ],   // facultatifs (Timoshenko, contraintes)
  "nodes":     [ { "id": 1, "xyz": [x, y, z] } ],
  "elements":  [ { "id": 1, "nodes": [i, j], "material": "S", "section": "R",
                   "formulation": "Euler-Bernoulli" | "Timoshenko",          // facultatif, Euler-Bernoulli par défaut
                   "vectorXZ": [x, y, z],                                     // facultatif : orientation de la section
                   "releases": [My_i, Mz_i, My_j, Mz_j] } ],                  // facultatif : rotules de flexion
  "supports":  [ { "node": 1, "fixed": [6 booléens], "prescribed": [6 valeurs] } ],   // prescribed facultatif
  "springs":   [ { "node": 1, "stiffness": [kx, ky, kz, krx, kry, krz] } ],         // kN/m, kN·m/rad, repère global
  "loadCases": [ {
      "id": 1, "name": "…",
      "nodalLoads":         [ { "node": 2, "force": [Fx, Fy, Fz], "moment": [Mx, My, Mz] } ],   // repère global
      "distributedLoads":   [ { "element": 1, "frame": "local" | "global", "start": [3], "end": [3], "a": a, "b": b } ],
      "pointLoads":         [ { "element": 1, "frame": "local" | "global", "position": x, "force": [3] } ],
      "distributedMoments": [ { "element": 1, "frame": "local" | "global", "start": [3], "end": [3], "a": a, "b": b } ]
  } ],
  "analysis": { "loadCases": [1, 2] }                    // facultatif : cas calculés, dans cet ordre ; défaut : tous
}
```

- `frame` vaut `local` par défaut. `end` absent : charge uniforme (`start`). `a` absent : 0 ; `b` absent : longueur de
  l'élément (abscisses depuis le nœud i, en m).
- Une liste absente est vide. Un membre inconnu est ignoré (champ d'une version future facultative).
- Toute donnée refusée lève une erreur qui nomme son emplacement (`materials[0] : membre « G » manquant`,
  `loadCases[1].distributedLoads[0].frame : …`, ou ligne et colonne pour une erreur de syntaxe). Le moteur ne corrige
  jamais une donnée : il la refuse.
- Conventions des axes, des charges et des signes : [theory/SIGN_CONVENTIONS.md](theory/SIGN_CONVENTIONS.md).
