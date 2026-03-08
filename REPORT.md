# Τελική αναφορά - LeanCoders

- Νικήτας Καραχάλιος (1115202200065) 
- Αριστείδης Σκυλλάς (1115202200163) 
- Στυλιανός Συνολάκης (1115202200177) 

Σε αυτό το README, γίνεται σύνοψη ολόκληρης της εφαρμογής. Πιο συγκεκριμένα, παρουσιάζεται εξήγηση κάθε σχεδιαστικής επιλογής και περιγράφεται η σταδιακή βελτίωση της απόδοσης σε βάθος χρόνου έπειτα από κάθε στάδιο κάθε παραδοτέου μέσα από πειράματα, πίνακες και διαγράμματα.


## Σύνοψη πρώτου παραδοτέου

Σε αυτό το σκέλος της εργασίας, υλοποιήσαμε τον τελεστή join υλοποιώντας τις 3 εκδοχές του hash join αλγορίθμου, αντικαθιστώντας τη βασική λύση του unordered map. Συνοπτικά οι χρόνοι:

| Εκδοχή              | Insert (ms) | Lookup (ms) | Insert+Lookup (ms) | Runtime (ms) |
|---------------------|------------:|------------:|-------------------:|-------------:|
| Robin Hood Hashing  |     3094.90 |    15408.63 |            18503.53|       111431 |
| Hopscotch Hashing   |     5323.54 |    13442.26 |            18765.80|       111662 |
| Cuckoo Hashing      |     2590.94 |    16508.10 |            19099.04|       108366 |
| std::unordered_map  |     2614.55 |    16967.60 |            19582.15|       111923 |

*Σημείωση: Μετά από αλλαγές στην υλοποίηση του Hopscotch για βελτίωση, το Runtime έπεσε στα 82230ms. Αυτή η υλοποίηση δεν χρησιμοποιήθηκε σε συνδυασμό με τις βελτιώσεις του 2ου παραδοτέου, ώστε να μην αλλοιωθεί το αντίστοιχο branch πριν τη βαθμολόγηση.*

## Σύνοψη δεύτερου παραδοτέου

### 1. Late materialization

Στο πρώτο στάδιο της εργασίας, στόχος ήταν ο καλύτερος χειρισμός strings. Με την τεχνική του late materialization αποφύγαμε να μεταφέρουμε άχρηστα δεδομένα κατά τη διάρκεια των joins. Αντί να κουβαλάμε όλες τις στήλες από τον πρώτο join, κρατάμε μόνο row IDs και κάνουμε materialize τις πραγματικές τιμές των στηλών μόνο στο τέλος, όταν πραγματικά χρειάζονται για το αποτέλεσμα. Αυτό μειώνει τον όγκο δεδομένων που μετακινούνται στη μνήμη και βελτιώνει την απόδοση κατά **26.4%**. Παρακάτω, αναλυτικά η επίδραση αυτής της βελτίωσης:

| Εκδοχή                          | Insert (ms) | Lookup (ms) | Insert+Lookup (ms) | Runtime (ms) |
|---------------------------------|------------:|------------:|-------------------:|-------------:|
| Late Mat. - std::unordered_map  |     1747.96 |    14026.68 |            15774.63|      **82744** |
| Late Mat. - Robin Hood Hashing  |     2991.17 |    10760.36 |            13751.53|      **82907** |
| Late Mat. - Hopscotch Hashing   |     5322.62 |     8597.22 |            13919.85|      **82185** |
| Late Mat. - Cuckoo Hashing      |     2645.17 |    12770.16 |            15415.33|      **84570** |

**Βελτίωση:** 82185 ms vs 111662 ms (Hopscotch P1) -> **26.4% μείωση**

### 2. Ζεύξεις σε Column-Store

Η αλλαγή σε column-store format ήταν η πιο σημαντική βελτίωση από άποψη αρχιτεκτονικής. Αποθηκεύοντας τα δεδομένα σε στήλες αντί για γραμμές, βελτιώσαμε δραστικά τη **cache locality**. Όταν κάνουμε scan ή projection σε συγκεκριμένες στήλες, διαβάζουμε συνεχόμενα blocks μνήμης αντί να πηδάμε ανάμεσα σε διάσπαρτες γραμμές. Αυτό σημαίνει πολύ λιγότερα cache misses και καλύτερη αξιοποίηση των cache lines. Το αποτέλεσμα είναι **79.8% μείωση** στο runtime.

| Εκδοχή                          | Insert (ms) | Lookup (ms) | Insert+Lookup (ms) | Runtime (ms) |
|---------------------------------|------------:|------------:|-------------------:|-------------:|
| Column_t - std::unordered_map   |     1726.79 |    12833.27 |            14560.06|      **24696** |
| Column_t - Robin Hood Hashing   |     3022.38 |     9344.75 |            12367.12|      **24085** |
| Column_t - Hopscotch Hashing    |     5332.03 |     7051.86 |            12383.89|      **22578** |
| Column_t - Cuckoo Hashing       |     2549.99 |    11232.85 |            13782.84|      **24200** |

**Βελτίωση:** 22578 ms vs 111662 ms (Hopscotch P1) -> **79.8% μείωση**

### 3. Single-threaded Unchained Hashtable

Η υλοποίηση του unchained hashtable ακολουθεί τη λογική του paper μέχρι και το Section 3.2, με έμφαση στο να κρατηθεί το probe path όσο το δυνατόν πιο απλό και φθηνό σε εντολές.

Σε επίπεδο αρχιτεκτονικής, χρησιμοποιούμε directory + adjacency array. Τα build-side tuples τοποθετούνται σε έναν συνεχόμενο πίνακα, ομαδοποιημένα κατά hash prefix, και το directory ορίζει ranges μέσα σε αυτόν τον πίνακα. Κατά το probe, αυτό μας επιτρέπει να κάνουμε καθαρό sequential scan για τα πιθανά matches, χωρίς pointer chasing και χωρίς επιπλέον έμμεσες προσπελάσεις μνήμης. Η επιλογή αυτή ακολουθεί το paper και στοχεύει ξεκάθαρα στη βελτίωση της cache locality στο hot path.

Το filtering των probes γίνεται με Bloom filters ενσωματωμένα στο directory entry. Και εδώ η υλοποίηση ακολουθεί τις επιλογές του paper (16-bit filter, precomputed tags), ώστε τα περισσότερα probes να απορρίπτονται πριν καν αγγιχτεί το adjacency array.

Μία δική μας σχεδιαστική επιλογή (το paper δεν εστίαζε σε δομή tuples) είναι ότι στο HashTuple αποθηκεύουμε και το 64-bit hash value, πέρα από το key και το row_id. Έτσι το hash υπολογίζεται μία φορά στο build και επαναχρησιμοποιείται στα υπόλοιπα περάσματα του build: slot counting, τοποθέτηση στο adjacency array, παραγωγή directory entries /Bloom filter tags. Με αυτό αποφεύγουμε επαναϋπολογισμούς CRC32+multiplication, κρατώντας το build πιο αποδοτικό.

Τέλος, η χρήση contiguous buffers και references των βοηθητικών vector (αντί για περιττά copies αντικειμένων) βοήθησε και αυτή στη μείωση του χρόνου, αφού προηγούμενες υλοποιήσεις ήταν πιο αργές. Το trade-off που προτείνει το paper: περισσότερη δουλειά στο build, αλλά ένα όσο το δυνατόν πιο προβλέψιμο και αποδοτικό probe path, αποδίδει αφού το τελικό αποτέλεσμα είναι **86.0% μείωση** στο runtime και σχεδόν **7x ταχύτερη εκτέλεση** από το Παραδοτέο 1.

| Εκδοχή                          | Insert (ms) | Lookup (ms) | Insert+Lookup (ms) | Runtime (ms) |
|---------------------------------|------------:|------------:|-------------------:|-------------:|
|      Unchained Hash Table       |     1143.93 |     6199.41 |             7343.33|      **15698** |

**Βελτίωση:** 15698 ms vs 111662 ms (Hopscotch P1) -> **86.0% μείωση**

## Σύνοψη 3ου τελικού παραδοτέου

### Βελτιστοποίηση Indexing

Στο πρώτο στάδιο του παραδοτέου, βελτιστοποιήσαμε τον τρόπο που οι στήλες INT32 χωρίς null τιμές διαχειρίζονται. Αντί να αντιγράφουμε τα δεδομένα στο `column_t`, δημιουργήσαμε index που δεικτοδοτεί απευθείας στις σελίδες της εισόδου. Η βελτιστοποίηση υλοποιήθηκε με την προσθήκη ενός νέου mode στο `column_t` (`REFERENCED` mode) που αποθηκεύει μόνο pointers στα αρχικά page data, χωρίς αντιγραφή.

Η helper function `int32_null_free()` καθορίζει αν μια στήλη είναι κατάλληλη για `REFERENCED` mode. Η συνάρτηση σαρώνει το header κάθε page και συγκρίνει τα πεδία num_rows και num_not_null. Αν είναι ίσα σε όλες τις σελίδες, η στήλη δεν περιέχει nulls και μπορεί να χρησιμοποιηθεί το `REFERENCED` mode. Η αποφυγή άσκοπων αντιγραφών δεδομένων μειώνει τη χρήση μνήμης (δεν δημιουργούνται duplicate buffers) & διατηρεί την αρχική cache locality των columnar pages.

```
Total runtime: 12154 ms

============================================================
SUMMARY ACROSS ALL 113 QUERIES:
============================================================
Total Insert Time:  1014.80 ms
Total Lookup Time:  7770.18 ms
Total Hash(Insert + Lookup) Time:    8784.98 ms
============================================================
```

**Βελτίωση:** 12154 ms vs 15698 ms (Παραδοτέο 2) -> **~22.5% μείωση**

### Παραλληλοποίηση κατασκευής hashtable

Για την παραλληλοποίηση της κατασκευής του hash table όπως λέει η εκφώνηση, πρώτα δημιουργούμε έναν Global Allocator level 1 όπου θα είναι υπεύθυνος για το preallocation της μνήμης και την κατανομή της στα level 2 και level 3 bump allocators. Οι level 2 bump allocators(1 ανά thread) πάνω στα large chunks που τους δίνει ο level 1, δημιουργούν small chunks μνήμης και τα δίνουν στους level 3 allocators. Οι level 3 allocator, όπου είναι ένας ανά partition σε κάθε thread, είναι υπεύθυνοι για το γράψιμο των HashTuples που διαβάζονται πάνω στα Small Chunks. Όλη αυτή η λειτουργία γίνεται wrap από την κλάση Slab Allocator όπου υπάρχει ένα για κάθε thread. Οι slab allocators κάνουν consume HashTuples ακολουθώντας τη λογική που παρουσιάζεται στις διαφάνειες. Σχετικά με το preallocation που κάνει ο GlobalAllocator η μνήμη που δεσμεύει είναι αρκετή ώστε με βάση τα queries που έχουμε να μην χρειαστεί κανένα επιπλέον allocation. Σε αυτή τη μνήμη το κάθε thread έχει ένα region μήμης με βάση το id του. Χρησιμοποιώντας αυτά έγινε η παράλληλη συλλογή tuples και η single threaded καταμέτρηση τους και merge ανά partition. Μετά με τις merged λίστες των hashtuples από κάθε partition, έγινε το παράλληλο χτίσιμο του hashtable.

#### Συλλογή tuples

Αφού εξηγήσαμε πως λειτουργούν τα slab allocators, το παράλληλο μάζεμα tuples γίνεται με work stealing. Οι γραμμές του build side χωρίζονται σε chunks των `COLLECT_CHUNK_SIZE` (4096) rows. Κάθε thread παίρνει atomically το επόμενο διαθέσιμο chunk μέσω `fetch_add`, δημιουργεί HashTuples (υπολογίζοντας hash με CRC32), και καλεί `consume_tuple()` που αποθηκεύει το tuple στον κατάλληλο Level3 allocator με βάση τα top bits του hash. Αυτή η προσέγγιση εξασφαλίζει μηδενικό contention αφού κάθε thread γράφει μόνο στους δικούς του allocators.

#### Μέτρηση tuples (Partition Exchange)

Μετά τη συλλογή, γίνεται single-threaded merge των partitions. Για κάθε partition, συγχωνεύονται οι linked lists από όλα τα threads με απλό pointer manipulation (το tail του ενός δείχνει στο head του επόμενου). Ταυτόχρονα μετράται το πλήθος tuples ανά partition και υπολογίζονται τα base indices με prefix sum.

#### Αντιγραφή tuples

Η αντιγραφή των tuples στον adjacency array γίνεται παράλληλα από 8 threads μέσω της συνάρτησης `post_process_partition` (αντίστοιχη με την `postProcessBuild` του paper). Κάθε thread αναλαμβάνει ένα partition και εκτελεί τρία περάσματα πάνω στα δεδομένα του. 

Στο πρώτο πέρασμα κάθε thread μετράει πόσο χώρο χρειάζεται κάθε slot στον tuples array και ταυτόχρονα χτίζει τα bloom filters με OR operations. Στο δεύτερο πέρασμα μετατρέπει αυτά τα μεγέθη σε πραγματικούς pointers που δείχνουν που θα αρχίζει κάθε slot, ξεκινώντας από τη δική του περιοχή στον tuples array που του έχει ανατεθεί. Στο τρίτο πέρασμα κάνει την πραγματική αντιγραφή των tuples στις σωστές θέσεις, ενημερώνοντας παράλληλα τους pointers καθώς προχωράει.

Το κλειδί της παραλληλοποίησης είναι ότι κάθε partition δουλεύει σε εντελώς ξεχωριστό εύρος slots από τα άλλα partitions, όπως υπολογίζεται από τη συνάρτηση `slot_range_for_partition`. Επειδή τα ranges δεν επικαλύπτονται, δεν χρειάζεται καθόλου synchronization. Η συνάρτηση `build_parallel` απλά δημιουργεί τα threads και περιμένει να τελειώσουν όλα στο τέλος.

*Σημείωση:* Η μόνη διαφοροποίηση από το paper είναι ότι απλοποιήσαμε τον υπολογισμό των slot ranges. Επειδή χρησιμοποιούμε πάντα αριθμό partitions που είναι δύναμη του 2 (8 partitions), ο τύπος του paper που χρησιμοποιεί bit shifts απλοποιείται με τον παρακάτω τρόπο:

```
k = 64 - shift
directory_size = 2^k

Paper's start = (partition << k) / numPartitions
              = (partition * 2^k) / numPartitions
              = (partition * directory_size) / numPartitions
              = partition * (directory_size / numPartitions)
              = partition * slots_per_part        (ο τύπος που χρησιμοποιούμε)

Paper's end = ((partition + 1) << k) / numPartitions
            = ((partition + 1) * 2^k) / numPartitions
            = (partition + 1) * (directory_size / numPartitions)
            = (partition + 1) * slots_per_part
            = partition * slots_per_part + slots_per_part
            = start + slots_per_part              (ο τύπος που χρησιμοποιούμε)   
```

*Σημείωση2:* Στα `Unchained` αρχεία κώδικα έχει διατηρηθεί και η single threaded υλοποίηση για να μπορούμε να επιβεβαιώσουμε στο unit testing, πως τα αποτελέσματα είναι όμοια και σωστά και στην νέα υλοποίηση.

*Σημείωση3:* Στο παράλληλο χτίσιμο του hash table, δεν έχει work stealing. Το δίλημμα που είχαμε ήταν ΤΙ θα κλέβει ένα thread από ένα άλλο. Η αρχική σκέψη ήταν να κλέβει ένα κομμάτι του partition που επεξεργάζεται το ένα thread, αλλά αυτό θα περιελάμβανε το thread που κλέβει κάτι να έχει τη γνώση του πιο partition επεξεργάζεται το thread του οποίου κλάπηκαν tuples. Θεωρήσαμε αυτή την ιδέα πολύ περίπλοκη για υλοποίηση. Μια άλλη ιδέα ήταν το thread να κλέβει ένα ολόκληρο partition που δεν έχει ανατεθεί σε thread. Αλλά με ισάριθμα partitions με threads, αυτό προφανώς δεν ήταν εφικτό.


#### Threaded Probing & Work Stealing

Σε αυτό το στάδιο του παραδοτέου, υλοποιήσαμε παράλληλο probing του unchained hashtable με work stealing για δυναμική κατανομή εργασίας μεταξύ των threads.

Το probing του hashtable εκτελείται παράλληλα από THEREADS_NUM threads. Κάθε thread διατηρεί τα δικά του τοπικά buffers αποτελεσμάτων (`thread_results`), αποφεύγοντας έτσι την ανάγκη για synchronization κατά την εγγραφή. Τα τοπικά buffers αποθηκεύουν τα αποτελέσματα σε column-store μορφή, διατηρώντας τα οφέλη cache locality που αποκτήσαμε στο Παραδοτέο 2.

Αντί για στατική κατανομή των rows στα threads χρησιμοποιούμε έναν κοινό atomic counter και κάθε thread "κλέβει" δουλειά δυναμικά. Συγκεκριμένα, oι γραμμές χωρίζονται σε chunks των `PROBE_CHUNK_SIZE` rows, κάθε thread καλεί `fetch_add(1)` στον `atomic counter` για να πάρει το επόμενο διαθέσιμο chunk. Όταν ένα thread τελειώσει το chunk του, παίρνει αμέσως το επόμενο χωρίς να περιμένει τα υπόλοιπα threads.

Αυτή η προσέγγιση εξασφαλίζει καλύτερο load balancing, καθώς threads που τυχαίνει να επεξεργάζονται "εύκολα" chunks (λιγότερα matches) δεν μένουν idle, αλλά συνεχίζουν να παίρνουν δουλειά. Το `fetch_add` είναι lock-free operation, επομένως δεν υπάρχει contention overhead.

Μετά το πέρας του probing, τα αποτελέσματα από όλα τα threads συγχωνεύονται σε ένα ενιαίο result set. Η συγχώνευση γίνεται σειριακά αφού κάθε thread έχει ολοκληρώσει, αποφεύγοντας την πολυπλοκότητα concurrent merging. Τα τοπικά buffers κάθε thread προστίθενται στο τελικό αποτέλεσμα διατηρώντας τη column-store δομή.

#### Experimenting on the parameters of the parallelism

Για τη σύγκριση των διαφορετικών διαμορφώσεων χρησιμοποιήσαμε το **Total queries runtime** αντί για μεμονωμένους χρόνους (Insert/Lookup) ή total runtime όπου εμφανίζεται στο τέλος(το οποίο περιέχει και άλλες ενέργειες), διότι περιλαμβάνει όλες τις φάσεις εκτέλεσης (collect, build, probe, merge) και αντικατοπτρίζει καλύτερα την πραγματική επίδοση του συστήματος.

Για να βρούμε τη βέλτιστη διαμόρφωση, πειραματιστήκαμε συστηματικά με 6 παραμέτρους:

| Παράμετρος | Εύρος που δοκιμάστηκε | Βέλτιστη τιμή |
|------------|----------------------|---------------|
| `THREADS_NUM` | 8, 16, 32 | **16** |
| `PARTITION_NUM` | 8, 16, 32 | **16** |
| `PROBE_CHUNK_SIZE` | 1024, 4096, 8192, 16384 | **8192** |
| `COLLECT_CHUNK_SIZE` | 2048, 4096, 8192 | **4096** |
| `SMALL_CHUNK_SIZE` | 8KB - 48KB | **20KB** |
| `LARGE_CHUNK_SIZE` | 1MB - 12MB | **2MB** |

**Μεθοδολογία:** Για κάθε διαμόρφωση τρέχαμε 3+ εκτελέσεις και κρατούσαμε την καλύτερη.

**Ανάλυση Παραμέτρων Παραλληλισμού:**

1. **THREADS_NUM / PARTITION_NUM = 16**: Ο βέλτιστος αριθμός threads. Με 8 threads το insert είναι γρήγορο αλλά το lookup αργό. Με 32 threads το overhead συγχρονισμού αυξάνεται πολύ. Το 16 δίνει την καλύτερη ισορροπία.

![Threads Comparison](plots/threads_comparison.png)

2. **PROBE_CHUNK_SIZE = 8192**: Το μέγεθος για παράλληλο probing. Μικρά chunks (1024) προκαλούν contention στο atomic counter. Μεγάλα chunks (16384) δημιουργούν load imbalance. Το 8192 είναι η ιδανική ισορροπία.

![Probe Chunk Comparison](plots/probe_chunk_comparison.png)

3. **SMALL_CHUNK_SIZE = 20KB**: Το μέγεθος των small chunks που δίνει ο Level2 allocator στους Level3 allocators για αποθήκευση HashTuples. Πολύ μικρά chunks (8KB) προκαλούν συχνές αιτήσεις νέων chunks από το Level2, αυξάνοντας το overhead. Πολύ μεγάλα chunks (32KB) σπαταλούν μνήμη όταν ένα partition έχει λίγα tuples και το chunk μένει μισογεμάτο. Το 20KB δίνει την καλύτερη ισορροπία μεταξύ overhead και memory utilization.

![Small Chunk Comparison](plots/small_chunk_comparison.png)

4. **LARGE_CHUNK_SIZE = 2MB**: Αυτή η παράμετρος δεν επηρεάζει σημαντικά την απόδοση επειδή όλη η μνήμη προ-δεσμεύεται στην αρχή με τον 4x multiplier. Δεν γίνεται ποτέ fallback σε malloc, οπότε το μέγεθος του large chunk απλά καθορίζει πόσο συχνά δίνει ο global allocator διευθύνσεις μνήμης στα επίπεδα κάτω από αυτόν, χωρίς κάποια δέσμευση.

![Large Chunk Comparison](plots/large_chunk_comparison.png)

5. **COLLECT_CHUNK_SIZE = 4096**: Το μέγεθος για παράλληλη συλλογή tuples στη φάση build. Μικρά chunks (2048) προκαλούν περισσότερα atomic operations. Μεγάλα chunks (8192) μπορούν να δημιουργήσουν ανισοκατανομή εργασίας. Το 4096 είναι η ιδανική ισορροπία.

#### Best Run

**Παράμετροι:**
| Παράμετρος | Τιμή |
|------------|------|
| `THREADS_NUM` | 16 |
| `PARTITION_NUM` | 16 |
| `PROBE_CHUNK_SIZE` | 8192 |
| `COLLECT_CHUNK_SIZE` | 4096 |
| `SMALL_CHUNK_SIZE` | 20 KB |
| `LARGE_CHUNK_SIZE` | 2 MB |

**Χρόνοι:**
| Μέτρηση | Χρόνος |
|---------|--------|
| Total queries runtime | 4987 ms |
| Total Insert Time | 395.24 ms |
| Total Lookup Time | 3216.82 ms |
| Total Hash Time | 3612.06 ms |
| **Total Runtime** | **6884 ms** |


**Μνήμη (βλ. `memory.txt`):**
| Μέτρηση | Τιμή |
|---------|------|
| Slab Allocator Preallocated | 29888 MB |
| Hash Table Memory | 1648.95 MB |
| Total Memory Used | 31537 MB |
| Avg per Query | 279.09 MB |

**Σύγκριση με Παραδοτέο 2:** Total runtime μειώθηκε από 15698ms σε 6884ms → **56% βελτίωση** χάρη στο parallelization.

![Overall Improvement](plots/overall_improvement.png)

![Hash Breakdown](plots/hash_breakdown.png)

#### Hardware

Τα πειράματα εκτελέστηκαν σε MacBook Pro με Apple M4 Pro:
- **CPU**: 14 cores (10 performance + 4 efficiency)
- **RAM**: 48 GB unified memory
- **L1 Cache**: 64 KB per core
- **L2 Cache**: 4 MB shared











