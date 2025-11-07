Ονόματα ομάδας: Αναστάσιος Αλεβιζάκης, Ευθυμία Γαυγιωτάκη, Κυριάκος-Πέτρος Αρμουτέλλης

E-mails: sdi2200003@di.uoa.gr, sdi2200027@di.uoa.gr, sdi2200012@di.uoa.gr

AM: 1115202200003, 1115202200027, 1115202200012

Compile and Run commands for Unit_Tests execution:

Compile:
cmake --build build --target unit_tests -j $(nproc)

Run:
./build/unit_tests

Compile and Run commands for Queries execution:

Compile:
cmake -S . -B build -DHASH_IMPLEMENTATION=(HOPSCOTCH or ROBIN or CUCKOO)
cmake --build build -- -j $(nproc) fast

Run:
time ./build/fast plans.json







RUNTIMES

Runtimes from all the implementations (Base, Robin_hood, Hopscotch, Cuckoo). All of them succeeded all queries while being executed. 

Base:

1st Attempt
Total runtime: 246680 ms

real    4m59.869s
user    4m50.496s
sys     0m29.969s

2nd Attempt
Total runtime: 280351 ms

real    5m40.458s
user    5m23.076s
sys     0m35.493s

3rd Attempt
Total runtime: 279020 ms

real    5m42.919s
user    5m25.601s
sys     0m36.336s

 
Robin_hood_hash (Load factor 0.53):

1st Attempt
Total runtime: 209191 ms

real    4m6.125s
user    4m11.905s
sys     0m25.712s

Robin_hood_hash (Load factor 0.5):

1st Attempt
Total runtime: 202103 ms

real    3m58.671s
user    4m6.541s
sys     0m24.549s

2nd Attempt
Total runtime: 202816 ms

real    3m58.076s
user    4m5.645s
sys     0m24.385s


Hopscotch_hash (Load factor 0.53):

1st Attempt
Total runtime: 229899 ms

real    4m30.235s
user    4m35.631s
sys     0m24.974s

Hopscotch_hash (Load factor 0.5):

1st Attempt
Total runtime: 228163 ms

real    4m25.732s
user    4m32.223s
sys     0m21.739s

2nd Attempt
Total runtime: 227309 ms

real    4m26.386s
user    4m32.348s
sys     0m22.160s


Cuckoo_hash:

1st Attempt
Total runtime: 210596 ms

real    4m10.305s
user    4m17.199s
sys     0m23.860s

2nd Attempt
Total runtime: 210052 ms

real    4m8.865s
user    4m16.347s
sys     0m23.159s