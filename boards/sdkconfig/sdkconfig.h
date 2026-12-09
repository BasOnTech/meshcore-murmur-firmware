#pragma once
// The prebuilt Arduino core's sdkconfig.h (found next in the include path), with the NimBLE host's buffers
// back to the sizes of NimBLE-Arduino 1.4 on Arduino 2.0.17. Arduino 4 configures its own NimBLE with
// 30 × 512 + 24 × 320 bytes of mbufs and 24 ACL buffers, all in internal RAM: about 23 KB more than
// before, measured on the M9 (BLE on: 77 KB used instead of 52 KB). NimBLE-Arduino builds its host from
// these values; the controller in the prebuilt libbt does not use them.
#include_next <sdkconfig.h>

#undef CONFIG_BT_NIMBLE_MSYS_1_BLOCK_COUNT
#define CONFIG_BT_NIMBLE_MSYS_1_BLOCK_COUNT 12
#undef CONFIG_BT_NIMBLE_MSYS_1_BLOCK_SIZE
#define CONFIG_BT_NIMBLE_MSYS_1_BLOCK_SIZE 256
#undef CONFIG_BT_NIMBLE_MSYS_2_BLOCK_COUNT
#define CONFIG_BT_NIMBLE_MSYS_2_BLOCK_COUNT 0
#undef CONFIG_BT_NIMBLE_TRANSPORT_ACL_FROM_LL_COUNT
#define CONFIG_BT_NIMBLE_TRANSPORT_ACL_FROM_LL_COUNT 12

// The host's own allocations (the mbuf pools above, GATT tables, connection state) in PSRAM, as ESP-IDF's
// CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_EXTERNAL does; the controller keeps its internal RAM. NimBLE-Arduino's
// allocator tests the INTERNAL mode first, which the core's sdkconfig sets.
#undef CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_INTERNAL
#define CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_EXTERNAL 1
