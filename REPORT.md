# Παραδοτέο 1 — LeanCoders

- Νικήτας Καραχάλιος (1115202200065)
- Αριστείδης Σκυλλάς (1115202200163)
- Στυλιανός Συνολάκης (1115202200177)

## Σύνοψη
Υλοποιήσαμε τρεις δομές κατακερματισμού (hash tables): Robin Hood Hashing, Hopscotch Hashing, και Cuckoo Hashing συγκρίνοντας τες με την baseline C++ `std::unordered_map`.

### Μετρική σύγκρισης
- Συγκρίνουμε μόνο το άθροισμα Insert + Lookup time ανά query (δηλαδή τον καθαρό χρόνο του hashtable).
- Το συνολικό runtime επηρεάζεται από join, διαχείριση μνήμης και άλλα βήματα που δεν βελτιστοποιήθηκαν στη φάση αυτή, άρα δεν αποτελεί καθαρό μέτρο της απόδοσης του hashtable.

## Συνοπτικά αποτελέσματα (όλα τα queries)
Οι τιμές είναι σε milliseconds (ms), όπως προέκυψαν από τα αρχεία καταγραφής.

| Εκδοχή              | Insert (ms) | Lookup (ms) | Insert+Lookup (ms) | Runtime (ms) |
|---------------------|------------:|------------:|-------------------:|-------------:|
| Robin Hood Hashing  |     3094.90 |    15408.63 |            18503.53|       111431 |
| Hopscotch Hashing   |     5323.54 |    13442.26 |            18765.80|       111662 |
| Cuckoo Hashing      |     2590.94 |    16508.10 |            19099.04|       108366 |
| std::unordered_map  |     2614.55 |    16967.60 |            19582.15|       111923 |
| Late Materialization - Robin Hood|     2990.84 |    10907.38 |            13898.22|        83063 |

Παρατήρηση: Με βάση τη μετρική σύγκρισης (Insert+Lookup), Robin Hood και Hopscotch εμφανίζουν τις χαμηλότερες συνολικές τιμές, ενώ η `std::unordered_map` λειτουργεί ως αξιόπιστο baseline.

---

## Αναλυτικά logs (όλα τα queries και οι χρόνοι)
Παρακάτω παρατίθενται αυτούσια τα αποτελέσματα από κάθε εκδοχή.

- [Robin Hood Hashing](runtimes/robinhood.txt)
- [Hopscotch Hashing](runtimes/hopscotch.txt)
- [Cuckoo Hashing](runtimes/cuckoo.txt)
- [std::unordered_map (baseline)](runtimes/unorderedmap.txt)

---

## Late Materialization 
Με την υλοποίηση Late Materialization, δοκιμάσαμε όλες τις hash table υλοποιήσεις:

| Εκδοχή                          | Insert (ms) | Lookup (ms) | Insert+Lookup (ms) | Runtime (ms) |
|---------------------------------|------------:|------------:|-------------------:|-------------:|
| Late Mat. - std::unordered_map  |     1747.96 |    14026.68 |            15774.63|        82744 |
| Late Mat. - Robin Hood Hashing  |     2991.17 |    10760.36 |            13751.53|        82907 |
| Late Mat. - Hopscotch Hashing   |     5322.62 |     8597.22 |            13919.85|        82185 |
| Late Mat. - Cuckoo Hashing      |     2645.17 |    12770.16 |            15415.33|        84570 |

---

## Column-Store (column_t)
Με την υλοποίηση Column-Store χρησιμοποιώντας `column_t`, δοκιμάσαμε όλες τις hash table υλοποιήσεις:

| Εκδοχή                          | Insert (ms) | Lookup (ms) | Insert+Lookup (ms) | Runtime (ms) |
|---------------------------------|------------:|------------:|-------------------:|-------------:|
| Column_t - std::unordered_map   |     1726.79 |    12833.27 |            14560.06|        24696 |
| Column_t - Robin Hood Hashing   |     3022.38 |     9344.75 |            12367.12|        24085 |
| Column_t - Hopscotch Hashing    |     5332.03 |     7051.86 |            12383.89|        22578 |
| Column_t - Cuckoo Hashing       |     2549.99 |    11232.85 |            13782.84|        24200 |

**Παρατηρήσεις:**
- Η **Hopscotch Hashing** επιτυγχάνει το καλύτερο συνολικό runtime (22,578 ms)
- Η **Robin Hood Hashing** παρουσιάζει την καλύτερη απόδοση Insert+Lookup (12,367.12 ms)
- Το Column-Store προσφέρει σημαντική επιπλέον βελτίωση σε σχέση με το Late Materialization:
  - Μείωση runtime από ~83s στα ~24s (~71% βελτίωση)
  - Μείωση Insert+Lookup time κατά ~10-20%