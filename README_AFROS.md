Ονόματα ομάδας: Αναστάσιος Αλεβιζάκης, Ευθυμία Γαυγιωτάκη, Κυριάκος-Πέτρος Αρμουτέλλης

E-mails: sdi2200003@di.uoa.gr, sdi2200027@di.uoa.gr, sdi2200012@di.uoa.gr

AM: 1115202200003, 1115202200027, 1115202200012


**ΣΗΜΕΙΩΣΗ: Η τελική αναφορά μας βρίσκεται στον φάκελο Report**


Compile and Run commands for Unit_Tests execution:

Compile:
cmake --build build --target unit_tests -j $(nproc)

Run:
./build/unit_tests

Compile and Run commands for Queries execution:

Compile:
cmake -S . -B build -DHASH_IMPLEMENTATION=HOPSCOTCH
            or
cmake -S . -B build -DHASH_IMPLEMENTATION=ROBIN
            or
cmake -S . -B build -DHASH_IMPLEMENTATION=CUCKOO   
            or
cmake -S . -B build -DHASH_IMPLEMENTATION=UNCHAINED         

cmake --build build -- -j $(nproc) fast

Run:
./build/fast plans.json






###### PART 1 ######

Κατανομή ομάδας:

Ως ομάδα τριών ατόμων μοιράσαμε την εργασία σε 3 κομμάτια, ο καθένας μας ασχολήθηκε με μία υλοποίηση κυρίως αλλά συζητήσαμε και κατανοήσαμε όλοι από λίγο την υλοποίηση των υπολοίπων. Συγκεκριμένα, ο Αναστάσιος Αλεβιζάκης (1115202200003) ασχολήθηκε με την Robin_hood, η Ευθυμία Γαυγιωτάκη (1115202200027) ασχολήθηκε μτ την Hopscotch και ο Κυριάκος-Πέτρος Αρμουτέλλης ασχολήθηκε με την Cuckoo.


Μικρή ανάλυση χρόνων:

Συγκεντρωτική Εικόνα (Load Factor 0.5 μόνο)
Υλοποίηση	    Runtime 
Robin Hood  	~202k ms
Cuckoo	        ~210k ms
Hopscotch       ~227k ms
Base	        ~270k ms

Η σειρά ταχύτητας από καλύτερη σε χειρότερη:
Robin Hood → Cuckoo → Hopscotch → Base

Συγκεκριμένα:

Robin Hood Hashing
Η Robin Hood σταθερά δείχνει την καλύτερη επίδοση στα 0.5 load factor.
• Ο αλγόριθμος Robin Hood ισορροπεί τις αποστάσεις από ιδανική θέση (probe distance).
• Με load factor 0.5, οι συγκρούσεις είναι λίγες αλλά υπάρχουν αρκετές ώστε η Robin Hood να λειτουργήσει σωστά,
δηλαδή να μειώνει μεγάλες αλυσίδες αναζήτησης κρατώντας όλα τα buckets πιο “ομοιόμορφα”.
• Κάνει insertion με μικρό overhead.
• Το search ωφελείται από μικρό μέσο probe length.
• Στο LF = 0.5 δεν πλησιάζει τις άσχημες περιπτώσεις όπου η Robin Hood γίνεται βαριά (πχ. πολλά shifts).

Cuckoo Hashing
Η Cuckoo πάει σχεδόν όσο καλά όσο η Robin Hood, με μικρή διαφορά.
• Η Cuckoo είναι πολύ καλή στο search: είτε βρίσκεις το key αμέσως στο h1, είτε στο h2.
• Το insertion έχει κόστος λόγω πιθανών displacements, αλλά στο load factor 0.5 τα cycles/rehashes είναι λίγα.
• Τα περιστασιακά displacements και το γεγονός πως το insertion έχει δύο πιθανές θέσεις και ενίοτε “σπρώχνει” entries — overhead που η Robin Hood δεν έχει.

Hopscotch Hashing
Λίγο πιο αργή από Cuckoo και RH.
• Οι μετακινήσεις (hops) μέσα στο hop neighborhood έχουν κόστος.
• Στο load factor 0.5 το hop neighborhood δεν είναι τεράστιο, αλλά είναι αρκετό για να προσθέσει μικρό overhead.
• Το insertion logic είναι πιο περίπλοκο από Robin Hood.
• Έχει περισσότερη bookkeeping δουλειά και πιο "βαριά" path fixes όταν το ideal bucket δεν είναι διαθέσιμο συγκριτικά με τις άλλες δύο υλοποιήσεις.

Base
• Είναι std::unordered_map-based, έχει μεγάλο overhead.
• Η default υλοποίηση δεν κάνει καμία ειδικευμένη βελτιστοποίηση για locality, probing, displacement.

Το Load_Factor=0.5 ηταν η βέλτιστη λύση γιατί:
• Οι συγκρούσεις είναι αισθητά μειωμένες.
• Ο πίνακας έχει πολύ χώρο.
• Οι αλγόριθμοι displacement έχουν ελάχιστο κόστος.
• Οι probe sequences παραμένουν μικρές και σταθερές.

Παρακάτω παρατίθονται αναλυτικά οι χρόνοι εκτέλεσης για όλες τις υλοποιήσεις, καθώς και κάποιοι χρόνοι με load_factor=0.53 στην αναζήτησή μας να βρούμε την βέλτιστη λύση, η οποία τελικά ήταν το 0.5.

RUNTIMES

Runtimes from all the implementations (Base, Robin_hood, Hopscotch, Cuckoo). All of them succeeded all queries while being executed. 

Base:

1st Attempt
Total runtime: 246680 ms

2nd Attempt
Total runtime: 280351 ms

3rd Attempt
Total runtime: 279020 ms




Robin_hood_hash (Load factor 0.53):

1st Attempt
Total runtime: 209191 ms


Robin_hood_hash (Load factor 0.5):

1st Attempt
Total runtime: 202103 ms

2nd Attempt
Total runtime: 202816 ms




Hopscotch_hash (Load factor 0.53):

1st Attempt
Total runtime: 229899 ms


Hopscotch_hash (Load factor 0.5):

1st Attempt
Total runtime: 228163 ms

2nd Attempt
Total runtime: 227309 ms




Cuckoo_hash:

1st Attempt
Total runtime: 210596 ms

2nd Attempt
Total runtime: 210052 ms








###### PART 2 ######

Latest commit & Tags:

Υπάρχουν αναρτημένα στο github 4 tags, ένα για το PART 1 (v1.0.0), το οποίο δεν μας αφορά πλέον, και τα τρία είναι για κάθε Task. Υπάρχουν τα εξής tags: TASK1.1, TASK1.2, TASK2. Αυτά όλα υπάρχουν και στα αμέσως προηγούμενα commits του τελικού, με τα αντίστοιχα ονόματα TASK1.1, TASK1.2, TASK2.

Το τελικό commit περιέχει στην execute.cpp την τελική υλοποίηση, δηλαδή για το Task 2 και το Task 3.
Στα inlude files, βρίσκεται η υλοποίηση της unchained–hash.h καθώς και η column_store.h, η οποία περιέχει τα απαραίτητα structs για page_t και column_t. Στα include βρίσκεται επίσης η απαραίτητη υλοποίηση της value_t.h, η οποία υποστηρίζει ήδη και τα προηγούμενα Tasks 1.1, 1.2.


Κατανομή ομάδας:

Ως ομάδα τριών ατόμων μοιράσαμε την εργασία, ο καθένας μας ασχολήθηκε εις βάθος με μία υλοποίηση κυρίως αλλά συζητήσαμε, κατανοήσαμε και βοηθησαμε όλοι από στην υλοποίηση των υπολοίπων. Συγκεκριμένα, όλοι μάζι υλοποιήσαμε το αρχικό ερώτημα 1.1, ο Αναστάσιος Αλεβιζάκης (1115202200003) ασχολήθηκε ειδικότερα με το 3ο ερώτημα Unchained Hash, η Ευθυμία Γαυγιωτάκη (1115202200027) ασχολήθηκε ειδικότερα με το 2ο ερώτημα Column Store και ο Κυριάκος-Πέτρος Αρμουτέλλης ασχολήθηκε ειδικότερα με το 1.2 απευθείας σε Columnar Table.


Λίγα λόγια για τις υλοπιήσεις:

Task 1.1:

Σε αυτό το μέρος της εργασίας, γίνεται εκτέλεση ενός query plan σε "row-based" μορφή χρησιμοποιώντας value_t, και υποστηρίζει table scans και hash joins. 

Οι συναρτήσεις read_string_from_column και materialize_value_t_to_Data διαβάζουν τιμές από τις στήλες των πινάκων (VARCHAR ή INT32) και μετατρέπουν τα εσωτερικά value_t σε χρήσιμα Data αντικείμενα.
Υποστηρίζονται NULLs, INT32 και strings (με references για μεγάλα strings).

Διαβάζει ένα ColumnarTable σε row-major μορφή value_t.
Χρησιμοποιεί bitmap για να ελέγξει αν μια τιμή είναι NULL.
Υποστηρίζει INT32 και VARCHAR (strings), με ξεχωριστή διαχείριση για long strings και continuation pages.
Υλοποιεί hash join μεταξύ δύο παιδιών (πινάκων) ενός join node.

Δημιουργεί hash table για το build side (αριστερό ή δεξί) και κάνει probe με την άλλη πλευρά.
Δημιουργεί αποτέλεσμα με όλες τις στήλες από αριστερά και δεξιά σύμφωνα με τα output_attrs.
Υποστηρίζονται μόνο INT32 join keys.

execute_impl εκτελεί αναδρομικά κάθε node του πλάνου:
Αν είναι JoinNode → κάνει hash join
Αν είναι ScanNode → κάνει table scan
Το τελικό αποτέλεσμα μετατρέπεται από value_t rows σε Data rows και μετά σε ColumnarTable.

Task 1.2:

Υπάρχουν συναρτήσεις για να διαβάζουν VARCHAR strings από σελίδες της στήλης (read_string_from_column) και για να μετατρέπουν τις εσωτερικές value_t τιμές (int, null, string_ref) σε πιο “φιλικά” αντικείμενα Data.
Υπάρχει και μια συνάρτηση που μετατρέπει ένα row-major αποτέλεσμα (value_t) σε Data rows, ώστε να είναι έτοιμο για τελικό output.

Σαρώνει ένα πίνακα στήλη-ανά-στήλη, παράγοντας row-major αποτέλεσμα με value_t.
Υποστηρίζει INT32 και VARCHAR (long/normal/continuation σελίδες) και χειρίζεται NULL values με bitmap.
Η εκτέλεση είναι παραλληλοποιημένη ανά στήλη για ταχύτερη επεξεργασία.

Υλοποιεί hash join για δύο πίνακες.
Δημιουργεί ένα hash table από το build-side (αριστερά ή δεξιά) και κάνει probe από την άλλη πλευρά.
Η run() είναι templated για τύπους κλειδιού (εδώ μόνο INT32 υποστηρίζεται).
Υπολογίζει και το mapping των output columns (ποιο column προέρχεται από ποιον πίνακα).

Παρέχεται Buffer που κρατάει τα αποτελέσματα στήλη-ανά-στήλη.
Όταν προστεθεί μια row, μετατρέπει τα value_t σε Data και τα τοποθετεί σε στήλες.
Μπορεί να μετατρέψει τις στήλες σε τελικό ColumnarTable.

Εκτελεί το hash join απευθείας σε στήλες αντί σε row-major μορφή.
Χρησιμοποιεί τον ColumnarBuffer για να συγκεντρώνει αποτελέσματα.
Γίνεται build & probe όπως στο κλασικό row-major join, αλλά με αποδοτικότερη columnar διάταξη.

Κλασική εκτέλεση hash join σε row-major μορφή.
Χρησιμοποιείται ως fallback αν δεν γίνεται columnar join.

execute_scan: σαρώνει έναν πίνακα και επιστρέφει row-major αποτέλεσμα.
execute_impl: αναδρομική εκτέλεση κόμβων πλάνου (scan ή join).

Η execute, αν η ρίζα του plan είναι join, χρησιμοποιεί optimized columnar join.
Αλλιώς, χρησιμοποιεί row-major pipeline (scan & joins).
Μετατρέπει το αποτέλεσμα σε ColumnarTable.

Task 2:

Εδώ πλέον, γίνεται η εκτέλεση ερωτημάτων σε μορφή columnar, δηλαδή τα δεδομένα και οι ενδιάμεσοι πίνακες αποθηκεύονται στήλη-προς-στήλη αντί για σειρά-προς-σειρά, πράγμα πιο αποδοτικό για μεγάλες βάσεις δεδομένων και αναλυτικά queries.

Η new_copy_scan_columnar διαβάζει στήλες από τον πίνακα (INT32 ή VARCHAR), χειρίζεται nulls, long strings και continuation pages.
Αποθηκεύει τα δεδομένα σε column_t, δηλαδή κάθε στήλη ξεχωριστά.

Η execute_hash_join_columnar_store κάνει join δύο στήλες με hash table (στην πράξη build & probe), χρησιμοποιώντας value_t και column_t.
Υποστηρίζεται μόνο για INT32 join keys.
Χρησιμοποιεί έναν wrapper HashMap όπου και ορίζεται ποιά θα είναι η συγκεκριμένη υλοποίηση hash table (robin_hood, hopscotch, cuckoo ή unchained).

Οι εσωτερικές τιμές value_t μπορούν να μετατραπούν σε generic Data τύπο με τη συνάρτηση materialize_value_t_to_Data.
Τελικά αποτελέσματα μπορούν να μετατραπούν από columnar σε row-based Table και πάλι σε columnar.

Η execute_impl_columnar καλεί αναδρομικά scan ή join nodes ανάλογα με το τι περιέχει ο node.
Η κορυφή της εκτέλεσης είναι η execute, που εκτελεί όλο το πλάνο columnar και επιστρέφει ColumnarTable.

Task 3:

Yλοποιείται μια εξειδικευμένη hash table χωρίς chaining, για γρήγορη αναζήτηση και join σε πίνακες, με χρήση mini-bloom filters.

Με λίγα λόγια, τι γίνεται εδώ:

Tuple: αποθηκεύει ένα key και ένα index (αναφορά σε γραμμή) μαζί με ένα 16-bit mini-bloom (bloom16) για γρήγορο έλεγχο πιθανών ταυτίσεων.

DirectoryEntry: δείχνει σε ένα range μέσα στο buffer όπου βρίσκονται όλα τα tuples για ένα συγκεκριμένο hash prefix και κρατά έναν συνολικό bloom mask για γρήγορο filtering.

buffer: μετά το finalize, όλα τα tuples είναι συνεχόμενα εδώ.

temp_buckets: προσωρινά buckets πριν το finalize, όπου εισάγονται τα keys.

Insert(key, idx): βάζει ένα tuple σε ένα προσωρινό bucket (υπολογίζει το hash prefix και bloom16).

Finalize():
Συγχωνεύει όλα τα προσωρινά buckets στο buffer.
Δημιουργεί για κάθε bucket ένα DirectoryEntry με start, end και συνολικό bloom mask.
Απελευθερώνει τα temp_buckets.

Search(key):
Υπολογίζει hash prefix και bloom16 του key.
Ελέγχει το bloom mask του directory entry — γρήγορος έλεγχος αν υπάρχει πιθανή αντιστοιχία.
Αν περάσει το bloom test, σαρώνει το buffer στο συγκεκριμένο range για ακριβή αντιστοιχία.
Επιστρέφει δείκτη σε vector με τα indices των ταιριασμένων keys.

Υποστηρίζονται πολλοί τύποι key (int, float, string, POD).
16-bit mini-bloom filter: χρησιμοποιούνται 4 bits από τον hash για γρήγορη αποβολή μη-ταιριασμένων keys πριν τον πλήρη έλεγχο.
Χρήση CRC32 για γενικούς POD τύπους.

Unchained: δεν χρησιμοποιεί linked lists ή pointers ανά bucket — όλα τα tuples αποθηκεύονται συνεχόμενα στο buffer.
Έχει πολύ γρήγορο probe: bloom16 μειώνει τις άσκοπες συγκρίσεις.
Thread-safe για αναγνώσεις: χρησιμοποιεί thread-local vector για τα αποτελέσματα.
Βελτιστοποιημένο για joins: αυτό το hash table χρησιμοποιείται συνήθως ως build-side σε hash join σε columnar executor.


RUNTIMES FOR ALL TASKS AND COMPARISON OF RUNTIMES BETWEEN PART 1 & PART 2:

Task 1.1

Runtimes (Executing the execute.cpp of 1.1 task):

Robinhood:

Total runtime: 142212 ms

Robin decreased it's runtime up to 30% comparing to the runtime of Part 1. 

Part 1 runtime: Total runtime: 202103 ms

Part 2 runtime: Total runtime: 142212 ms

Check for runtime with unchained hash implementation:

Unchained:

Total runtime: 139282 ms




Task 1.2

Runtimes (Executing the execute.cpp of 1.2 task):

Robinhood:

Total runtime: 138390 ms

Robin decreased it's runtime up to 34% comparing to the runtime of Part 1. 

Part 1 runtime: Total runtime: 202103 ms

Part 2 runtime: Total runtime: 138390 ms

Check for runtime with unchained hash implementation:

Unchained:

Total runtime: 139595 ms




Task 2

Runtimes (Executing the execute.cpp of task 2):

Robin:

Total runtime: 50083 ms

Robin decreased it's runtime up to 75% comparing to the runtime of Part 1. 

Part 1 runtime: Total runtime: 202103 ms

Part 2 runtime: Total runtime: 50083 ms




Task 3

Unchained:

Total runtime: 46529 ms

Unchained achived even greater runtime, hitting a percentage of 77% faster than the runtime of Part 1

Part 1 runtime: Total runtime: 202103 ms

Part 2 runtime: Total runtime: 46529 ms








##### PART 3 #####


**ΣΗΜΕΙΩΣΗ: Η τελική αναφορά μας βρίσκεται στον φάκελο Report**


Κατανομή ομάδας:

Ως ομάδα τριών ατόμων μοιράσαμε την εργασία, ο καθένας μας ασχολήθηκε εις βάθος με μία υλοποίηση κυρίως αλλά συζητήσαμε, κατανοήσαμε και βοηθησαμε όλοι από στην υλοποίηση των υπολοίπων. Συγκεκριμένα, όλοι μάζι υλοποιήσαμε το αρχικό ερώτημα Βελτιστοποίηση indexing, ο Αναστάσιος Αλεβιζάκης (1115202200003) ασχολήθηκε ειδικότερα με την Παραλληλοποίηση κατασκευής hash table και την Συλλογή tuples, η Ευθυμία Γαυγιωτάκη (1115202200027) ασχολήθηκε ειδικότερα με Μέτρηση tuples και ο Κυριάκος-Πέτρος Αρμουτέλλης ασχολήθηκε ειδικότερα με την Αντιγραφή των tuples και το work stealing. Η τελική αναφορά δουλεύτηκε από κοινού.


Σύμφωνα με τις προτάσεις διόρθωσης για το PART 2, υλοποιήθηκαν οι ακόλουθες βελτιώσεις:

 - Αρχικά χρησιμοποιούταν ένας custom αλγόριθμος crc32 για τον υπολογισμό του hash. Η υλοποίηση αυτή αντικαταστάθηκε από την ενσωματωμένη υλοποίηση CRC32 της Intel, η οποία αξιοποιεί τις οδηγίες SSE4.2. Η αλλαγή αυτή οδήγησε σε μείωση του συνολικού χρόνου εκτέλεσης από 46.529 ms σε 44.368 ms. (Χρόνοι αναφοράς αφορούν το Part 2, σε όλο το PART 3 χρησιμοποιούμε την CRC32 της Intel).

 - Στην column_store.h, η παλιά συμπεριφορά διατηρείται για στήλες με NULLs, VARCHAR και για τα αποτελέσματα joins, ενώ για απλές INT32 στήλες χωρίς NULLs επιτυγχάνεται zero-copy πρόσβαση και καλύτερη απόδοση.


Σημείωση σχετικά με τον φάκελο Final Report Helping txts:
  
  Αυτά τα αρχεία είναι καθαρό, πειραματικό output από μετρήσεις χρόνου/CPU/μνήμης και δείχνουν ακριβώς όσα χρειάστηκαμε για την τελική αναφορά, δεν επηρεάζουν καθόλου την υλοποίηση μας.
  time_clean.txt — Τελική συνολική μέτρηση (best run).
  wall_t1.txt — Εκτέλεση με 1 thread.
  wall_t2.txt — Εκτέλεση με 2 threads.
  wall_t4.txt — Εκτέλεση με 4 threads.
  wall_t8.txt — Εκτέλεση με 8 threads.
  wall_t16.txt — Εκτέλεση με 16 threads.  


Λίγα λόγια για την υλοποίηση μας:

  Η execute.cpp πλέον:

    Υλοποιεί έναν columnar εκτελεστή query plans με βασικό τελεστή ένα πλήρως παραλληλοποιημένο partitioned hash join. Κατά το scan κάνει “view-based” ανάγνωση για INT32 στήλες χωρίς NULLs (χωρίς αντιγραφές) και materialization μόνο όταν υπάρχουν NULLs ή VARCHAR/long strings, χρησιμοποιώντας value_t/string refs. Στο join: κάνει parallel συλλογή tuples σε partitions, συγχώνευση partitions, κατασκευή συμπαγούς tuple storage και packed directory (με tag/bloom masks) μέσω count + prefix sum + copy, και στη συνέχεια parallel probing με dynamic scheduling/work stealing (atomic task counter) και thread-local buffers, πριν από single-threaded aggregation των αποτελεσμάτων. Ο αριθμός threads μπορεί να οριστεί από τη μεταβλητή περιβάλλοντος CONTEST_THREADS, κάτι το οποίο χρησιμοποιήθηκε για την ολοκλήρωση της τελικής αναφοράς.  


  Προστέθηκε στα include το αρχείο hash_helpers:
  
    Ορίζει το compute_tag_mask(): φτιάχνει ένα 16-bit “tag/bloom mask” από το hash, ώστε στο probing να γίνεται γρήγορο φιλτράρισμα (να αποφεύγεις άσκοπες συγκρίσεις/προσπελάσεις αν ένα directory slot σίγουρα δεν μπορεί να περιέχει το key).

    Ορίζει τις δομές για το build phase:
    BuildTuple: (hash, key, rowid) για κάθε tuple της build πλευράς.
    TupleChunk: “μπλοκ” σταθερού μεγέθους (1024 tuples) σε συνδεδεμένη λίστα.
    ThreadPartitionCollector: per-thread συλλέκτης partitions που αποθηκεύει build tuples σε chunks ανά partition, με block allocator (μειώνει allocations/contension και κάνει τη συλλογή γρήγορη).

    Ορίζει τις δομές για το work stealing / dynamic scheduling στο probe phase:
    TASK_GRAIN: πόσα probe row-ids έχει κάθε task (granularity).
    ProbeTask: περιγράφει ένα κομμάτι δουλειάς probing (partition + ποιο thread “το είχε” + range indices).

    Με λίγα λόγια, δίνει τα data structures και τα helpers για efficient partitioned build (με chunk/block allocation) και parallel probing (με tasks/work-stealing) στο hash join.


  Η column_store.h:

    Παρέχει πλέον υποστήριξη view mode για INT32 στήλες χωρίς NULL τιμές, ώστε να αποφεύγεται η αντιγραφή των δεδομένων από τις εισόδους. Αντί να δημιουργούνται νέες σελίδες value_t, το column_t μπορεί πλέον να κρατά pointers απευθείας στις raw σελίδες των input columns και να διαβάζει τις τιμές.

    Συγκεκριμένα, προστέθηκαν πεδία για view mode (flags και πίνακες με pointers και prefix indices), καθώς και η μέθοδος set_view_int32_no_nulls, η οποία ενεργοποιεί τη λειτουργία αυτή και απενεργοποιεί το owned storage. Εισήχθη επίσης η μέθοδος get_val, η οποία επιστρέφει τιμές τόσο από owned pages όσο και από raw pages όταν το column βρίσκεται σε view mode.

    Το get() πλέον δεν επιτρέπεται σε view mode (καθώς δεν υπάρχει αποθηκευμένο value_t&), ενώ το append() απενεργοποιεί αυτόματα το view mode και επιστρέφει στο κανονικό owned storage όταν χρειαστεί να προστεθούν νέες τιμές. Έτσι, η παλιά συμπεριφορά διατηρείται για στήλες με NULLs, VARCHAR και για τα αποτελέσματα joins, ενώ για απλές INT32 στήλες χωρίς NULLs επιτυγχάνεται zero-copy πρόσβαση και καλύτερη απόδοση.


Ενδεικτικοί χρόνοι εκτέλεσης, κατά την υλοποίηση κομματιών του PART 3 της εργασίας:

- Βελτιστοποίηση indexing runtime: Total runtime: 51216 ms

- Παραλληλοποίηση runtime (Work stealing only missing): Total runtime: 31807 ms

- Παραλληλοποίηση runtime fully implemented (Work stealing implemented): Total runtime: 28690 ms,  real    0m55.833s, user    1m56.810s, sys     0m16.562s


Τελικά runtimes ανά hash implementation:

- HOPSCOTCH RUNTIME: Total runtime: 30925 ms

- ROBINHOOD RUNTIME: Total runtime: 30575 ms

- CUCKOO RUNTIME: Total runtime: 32127 ms

- UNCHAINED RUNTIME: Total runtime: 28561 ms


