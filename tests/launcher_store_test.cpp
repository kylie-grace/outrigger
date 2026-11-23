// SPDX-License-Identifier: GPL-3.0-or-later
// Included after exact extracted Launcher functions by launcher_store_run.py.
std::vector<uint8_t> flash(0x1000000, 0xFF);
esp_partition_t hostRunning{0x10000};
std::vector<FlashOp> erases;
unsigned writes = 0, tableWrites = 0, nvsWrites = 0, uiChoices = 0;
String chooseLabel;
std::vector<String> linkedFat;
String linkedSpiffs;
namespace lnvs { std::map<std::string, String> registry; }

static LauncherPartitionEntry entry(uint8_t type, uint8_t subtype, uint32_t at, uint32_t size, const char* label) {
    LauncherPartitionEntry out;
    out.type = type; out.subtype = subtype; out.offset = at; out.size = size;
    strncpy(out.label, label, sizeof(out.label) - 1); return out;
}
static LauncherPartitionTable fixture(uint32_t storeBytes) {
    LauncherPartitionTable table;
    table.flashSize = 0x1000000;
    table.entries = {
        entry(1, 2, 0x9000, 0x5000, "nvs"), entry(1, 0, 0xE000, 0x2000, "otadata"),
        entry(0, 0x20, 0x10000, 0x180000, "launcher"), entry(1, 3, 0x190000, 0x10000, "coredump"),
        entry(0, 0x10, 0x1A0000, 0x220000, "fm1bud"), entry(0, 0x11, 0x3C0000, 0x200000, "vdeck"),
        entry(0, 0x12, 0x5C0000, 0x200000, "outrig"), entry(1, 0x40, 0x7C0000, storeBytes, "outr_store"),
    };
    assert(launcherPartitionValidate(table)); return table;
}
static void seed(const LauncherPartitionTable& table) {
    std::fill(flash.begin(), flash.end(), uint8_t(0xFF));
    for (const auto& p : table.entries) {
        unsigned salt = 0;
        for (char c : std::string(p.label)) salt = salt * 33 + static_cast<unsigned char>(c);
        for (uint32_t i = 0; i < p.size; ++i) flash[p.offset + i] = static_cast<uint8_t>(salt + i * 17 + (i >> 12));
        if (!strcmp(p.label, "outr_store")) {
            // Matching-size LittleFS probe exercises real patch code's no-rewrite path.
            memcpy(flash.data() + p.offset + 8, "littlefs", 8);
            const uint32_t blockSize = 4096, blocks = p.size / blockSize;
            memcpy(flash.data() + p.offset + 0x18, &blockSize, 4);
            memcpy(flash.data() + p.offset + 0x1C, &blocks, 4);
        }
    }
    erases.clear(); writes = tableWrites = nvsWrites = uiChoices = 0;
}
static std::vector<uint8_t> contents(const LauncherPartitionTable& table, const char* label) {
    const auto* p = launcherPartitionFindByLabel(table, label); assert(p);
    return {flash.begin() + p->offset, flash.begin() + p->offset + p->size};
}
static void sameIdentity(const LauncherPartitionTable& a, const LauncherPartitionTable& b, const char* label, bool sameOffset = true) {
    const auto* p = launcherPartitionFindByLabel(a, label); const auto* q = launcherPartitionFindByLabel(b, label);
    assert(p && q && p->type == q->type && p->subtype == q->subtype && p->size == q->size);
    if (sameOffset) assert(p->offset == q->offset);
}
static void noEraseBefore(uint32_t at) { for (const auto& op : erases) assert(op.address >= at); }

static void preservationCases(uint32_t storeBytes) {
    printf("Testing custom store size 0x%X\n", unsigned(storeBytes));
    lnvs::registry.clear(); linkedFat.clear(); linkedSpiffs = ""; chooseLabel = "";
    String error;
    auto baseline = fixture(storeBytes); seed(baseline);
    assert(!launcherPartitionFindByLabel(baseline, "launcher")->isOtaApp());
    assert(launcherPartitionFindByLabel(baseline, "launcher")->isFactoryOrTestApp());
    auto store = *launcherPartitionFindByLabel(baseline, "outr_store");
    assert(!launcherPartitionIsRemovableInstallData(store));
    store.subtype = 0x82; assert(launcherPartitionIsRemovableInstallData(store));
    store.subtype = 0x83; assert(launcherPartitionIsRemovableInstallData(store));
    puts("PASS custom subtype protects store; unique label alone does not");

    for (bool removeSpiffs : {false, true}) {
        auto table = baseline;
        table.entries.push_back(entry(1, 0x81, 0xDC0000, 0x10000, "sys"));
        table.entries.push_back(entry(1, 0x82, 0xDD0000, 0x10000, "assets"));
        table.entries.push_back(entry(1, 0x83, 0xDE0000, 0x10000, "storage"));
        assert(launcherPartitionRemoveInstallDataPartitions(table, removeSpiffs));
        for (const char* label : {"launcher", "fm1bud", "vdeck", "outrig", "outr_store"}) sameIdentity(baseline, table, label);
        assert(erases.empty() && writes == 0);
    }
    puts("PASS actual default install-data reclaim passes retain all apps and custom store");

    auto full = baseline;
    const uint32_t storeEnd = 0x7C0000 + storeBytes;
    full.entries.push_back(entry(1, 0x41, storeEnd, 0x1000000 - storeEnd, "reserved"));
    std::vector<LauncherInstallDataPartition> payloads;
    LauncherPartitionEntry selected;
    chooseLabel = "Use outrig partition";
    assert(launcherSelectInstallLayout(full, 0x200000, "outrnew", payloads, selected, error));
    assert(uiChoices && selected.offset == 0x5C0000);
    for (const char* label : {"launcher", "fm1bud", "vdeck", "outr_store"}) sameIdentity(baseline, full, label);
    assert(erases.empty() && writes == 0);
    puts("PASS actual install-layout selection replaces only explicitly chosen Outrigger app");

    lnvs::registry = {{"fm1bud", "FM1 Buddy"}, {"vdeck", "Stream Deck"}, {"outrig", "Outrigger"},
                      {"f_outrig", "outr_store"}, {"s_outrig", "outr_store"}, {"n_outrig", "abcd"},
                      {"orphan", "gone"}, {"s_orphan", "outr_store"}};
    assert(launcherPruneAppRegistry(baseline));
    assert(lnvs::registry.count("fm1bud") && lnvs::registry.count("vdeck") && lnvs::registry.count("outrig"));
    assert(lnvs::registry.count("f_outrig") && lnvs::registry.count("s_outrig"));
    assert(!lnvs::registry.count("orphan") && !lnvs::registry.count("s_orphan"));
    assert(erases.empty() && writes == 0 && nvsWrites == 2);
    puts("PASS actual registry pruning changes only stale l_apps metadata, not partitions");

    auto sparse = baseline;
    launcherPartitionFindByLabel(sparse, "outr_store")->offset += 0x100000;
    seed(sparse); const auto beforeMove = contents(sparse, "outr_store");
    auto compact = sparse;
    assert(launcherPartitionCompact(compact, &error));
    assert(launcherPartitionFindByLabel(compact, "outr_store")->offset == 0x7C0000);
    assert(launcherPartitionMigrateMovedData(sparse, compact, &error));
    assert(contents(compact, "outr_store") == beforeMove);
    for (const char* label : {"launcher", "fm1bud", "vdeck", "outrig"}) sameIdentity(sparse, compact, label);
    noEraseBefore(0x7C0000);
    puts("PASS actual compaction + forward overlapping raw migration preserve the entire store");

    auto backwards = baseline;
    seed(backwards); const auto beforeRight = contents(backwards, "outr_store");
    auto right = backwards; launcherPartitionFindByLabel(right, "outr_store")->offset += 0x200000;
    assert(launcherPartitionMigrateMovedData(backwards, right, &error));
    assert(contents(right, "outr_store") == beforeRight); noEraseBefore(0x7C0000);
    puts("PASS actual reverse overlapping raw migration preserves the entire store");

    currentTable = baseline; seed(currentTable); const auto beforeDelete = contents(currentTable, "outr_store");
    const auto fm1 = contents(currentTable, "fm1bud"), vdeck = contents(currentTable, "vdeck");
    const auto launcher = contents(currentTable, "launcher");
    // Even stale/overbroad link metadata cannot select custom0x40 as FAT or SPIFFS.
    linkedFat = {"outr_store"}; linkedSpiffs = "outr_store";
    assert(launcherDeleteAppByLabel("outrig"));
    assert(!launcherPartitionFindByLabel(currentTable, "outrig"));
    sameIdentity(baseline, currentTable, "outr_store", false);
    assert(contents(currentTable, "outr_store") == beforeDelete);
    assert(contents(currentTable, "fm1bud") == fm1 && contents(currentTable, "vdeck") == vdeck && contents(currentTable, "launcher") == launcher);
    assert(tableWrites == 1); noEraseBefore(0x5C0000);
    puts("PASS actual uninstall erases selected app; store survives relocation; unrelated apps unchanged");

    currentTable = baseline; seed(currentTable); bool removed = false;
    assert(launcherUpdateRepairPartitionTable(0, &removed) && !removed && tableWrites == 0);
    assert(launcherUpdateRepairPartitionTable(0x5C0000, &removed) && removed && tableWrites == 1);
    for (const char* label : {"launcher", "fm1bud", "vdeck", "outr_store"}) sameIdentity(baseline, currentTable, label);
    assert(erases.empty() && writes == 0);
    currentTable = baseline; launcherPartitionRemoveEntryByOffset(currentTable, 0x9000);
    assert(launcherUpdateRepairPartitionTable(0, &removed));
    for (const char* label : {"launcher", "fm1bud", "vdeck", "outrig", "outr_store"}) sameIdentity(baseline, currentTable, label);
    assert(erases.empty() && writes == 0);
    puts("PASS actual table-repair policy retains valid custom store and unrelated apps");

    auto explicitDelete = baseline;
    assert(launcherPartitionRemoveEntryByOffset(explicitDelete, 0x7C0000));
    assert(!launcherPartitionFindByLabel(explicitDelete, "outr_store"));
    puts("PASS explicit advanced deletion remains destructive (documented exclusion)");
    puts("Preservation source checks passed; no physical hardware or power-loss claim");
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    preservationCases(0x400000);
    preservationCases(0x600000);
}
