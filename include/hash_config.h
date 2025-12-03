    #pragma once

    #if defined(HASH_ROBIN)
    #include "../include/robin_hood_hash.h"
    template <class T>
    using HashTable = RobinHoodHashTable<T>;

    #elif defined(HASH_HOPSCOTCH)
    #include "../include/hopscotch_hash.h"
    template <class T>
    using HashTable = HopscotchHashTable<T>;

    #elif defined(HASH_CUCKOO)
    #include "../include/cuckoo_hash.h"
    template <class T>
    using HashTable = CuckooHashTable<T>;

    #elif defined(HASH_UNCHAINED)
    #include "../include/unchained_hash.h"
    template <class T>
    using HashTable = UnchainedHashTable<T>;

    #else
    #error "No hash implementation selected (HASH_ROBIN / HASH_HOPSCOTCH / HASH_CUCKOO / HASH_UNCHAINED)"
    #endif
