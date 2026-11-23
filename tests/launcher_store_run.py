"""Compile exact Launcher function text against bounded in-memory host I/O.

No decision logic is translated to Python. Source commit + clean diff are required;
SHA256 of each source file/function is retained beside the generated C++ and logs.
"""
import argparse
import datetime
import hashlib
import json
from pathlib import Path
import re
import subprocess

ROOT = Path(r"F:\ESP32Platform")
LAUNCHER = ROOT / "src/launcher"
EXPECTED = "fa44f46e27a6ac6dc2b3cd0db9d729c92b714317"
HERE = Path(__file__).parent

def function(text, name):
    pattern = re.compile(r"^[A-Za-z_][A-Za-z0-9_:<> *&\n]*\b" + re.escape(name) + r"\(", re.M)
    match = pattern.search(text)
    if not match:
        raise ValueError("Function missing: " + name)
    start = match.start()
    brace = text.index("{", match.end())
    depth = 0
    tokens = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|[{}]', re.S)
    for token in tokens.finditer(text, brace):
        if token.group() == "{": depth += 1
        elif token.group() == "}":
            depth -= 1
            if depth == 0: return text[start:token.end()]
    raise ValueError("Unbalanced function: " + name)

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--compiler", required=True)
    args = parser.parse_args()
    commit = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=LAUNCHER, text=True).strip()
    files = ["src/partition_table_model.cpp", "src/partition_table_model.h", "src/partition_install_layout.cpp", "src/partition_install_layout.h", "src/app_registry.cpp", "src/idf/idf_update.cpp", "src/littlefs_patch.cpp"]
    # UI-only descendants are fine; any preservation-policy source change needs review.
    subprocess.run(["git", "diff", "--exit-code", EXPECTED, "HEAD", "--", *files], cwd=LAUNCHER, check=True, capture_output=True)
    subprocess.run(["git", "diff", "--exit-code", "HEAD", "--", *files], cwd=LAUNCHER, check=True, capture_output=True)
    audit = ROOT / "audit/host-tests" / (datetime.datetime.now().strftime("%Y%m%d-%H%M%S") + "-launcher-store")
    audit.mkdir(parents=True)
    manifest = {"launcher_commit": commit, "policy_baseline": EXPECTED, "files": {}, "functions": {}, "harness": {}}
    for name in ["launcher_store_host.h", "launcher_store_test.cpp", "launcher_store_run.py", "launcher_store_run.ps1"]:
        data = (HERE / name).read_bytes()
        manifest["harness"][name] = hashlib.sha256(data).hexdigest()
        (audit / name).write_bytes(data)
    sources = {}
    for name in files:
        data = (LAUNCHER / name).read_bytes()
        manifest["files"][name] = hashlib.sha256(data).hexdigest()
        sources[name] = data.decode("utf-8-sig").replace("\r\n", "\n")
    def pick(file, names):
        out = []
        for name in names:
            value = function(sources[file], name)
            manifest["functions"][file + ":" + name] = hashlib.sha256(value.encode()).hexdigest()
            out.append(value)
        return "\n\n".join(out) + "\n"
    def header(name):
        return re.sub(r"^#include[^\n]*\n", "", sources[name], flags=re.M)
    model = "src/partition_table_model.cpp"
    parts = ['#include "' + (audit / "launcher_store_host.h").as_posix() + '"\n', header("src/partition_table_model.h"), header("src/partition_install_layout.h")]
    sdk = ROOT / "tools/platformio/packages/framework-arduinoespressif32-libs/esp32s3/include/bootloader_support/include/esp_flash_partitions.h"
    sdk_bytes = sdk.read_bytes()
    manifest["files"][str(sdk)] = hashlib.sha256(sdk_bytes).hexdigest()
    defines = re.findall(r"^#define\s+(?:PART_[A-Z0-9_]+|ESP_PARTITION_MAGIC(?:_MD5)?)\s+0x[0-9a-fA-F]+\s*$", sdk_bytes.decode(), re.M)
    parts += ["\n".join(defines) + "\n"]
    constants = sources[model][sources[model].index("constexpr uint16_t kPartitionMagic"):sources[model].index("struct HeapCapsDeleter")]
    manifest["functions"]["partition_model_constants"] = hashlib.sha256(constants.encode()).hexdigest()
    parts += [constants]
    parts += ['uint32_t LAUNCHER_DEFAULT_SPIFFS_SIZE=0x70000, LAUNCHER_DEFAULT_FAT_SIZE=0x70000;\n']
    # Model helpers and public functions are copied verbatim, including bodies and lambdas.
    parts += ["namespace {\n", pick(model, ["aligned", "alignUp", "isProtectedDataSubtype", "samePartitionIdentity", "findSourcePartition", "setError", "getFlashSize"]), "}\n", pick(model, ["LauncherPartitionEntry::isApp", "LauncherPartitionEntry::isData", "LauncherPartitionEntry::isOtaApp", "LauncherPartitionEntry::isFactoryOrTestApp", "launcherPartitionValidate", "launcherPartitionAlignment", "launcherPartitionCompact"])]
    # Real LittleFS patch code, isolated only to avoid duplicate internal helper names.
    littlefs = sources["src/littlefs_patch.cpp"]
    constants = littlefs[littlefs.index("constexpr uint32_t kLittlefsSuperblockType"):littlefs.index("void setError")]
    parts += ["namespace real_littlefs {\n", constants, pick("src/littlefs_patch.cpp", ["setError", "readLe32", "readBe32", "writeLe32", "alignUp", "littlefsCrc", "looksLikeLittlefsSuperblock", "patchLittlefsRootCommit", "launcherPatchReducedLittlefsSuperblocks"]), "}\n"]
    parts += ["bool launcherPatchReducedLittlefsSuperblocks(const LauncherPartitionEntry& entry,String* error){return real_littlefs::launcherPatchReducedLittlefsSuperblocks(entry.offset,entry.size,error,nullptr);}\n"]
    parts += [pick(model, ["launcherPartitionMigrateMovedData"])]
    # The full public allocation/label/payload helper span, excluding OTA hardware metadata.
    span = sources[model][sources[model].index("LauncherPartitionEntry *launcherPartitionFindByLabel"):sources[model].index("bool launcherPartitionSetOtaBoot(")]
    manifest["functions"]["partition_model_allocation_span"] = hashlib.sha256(span.encode()).hexdigest()
    parts += [span, pick("src/partition_install_layout.cpp", ["launcherPrepareInstallDataPartitions", "launcherSelectInstallLayout"])]
    # Hardware read/table commits/OTA metadata are explicit stand-ins, not claimed tested.
    parts += ['LauncherPartitionTable currentTable;\nbool launcherPartitionReadCurrent(LauncherPartitionTable& out,String*){out=currentTable;return true;}\nbool launcherPartitionReadCurrentUnchecked(LauncherPartitionTable& out,String*){out=currentTable;return true;}\nbool launcherPartitionWriteGeneratedTable(const LauncherPartitionTable& in,String*){currentTable=in;++tableWrites;return true;}\nbool launcherPartitionClearOtaBoot(const LauncherPartitionTable&,String*){return true;}\n']
    parts += ['const char* kNamespace="l_apps";\n', pick("src/app_registry.cpp", ["normalizeOtaSubtypes", "launcherPruneAppRegistry", "launcherDeleteAppByLabel"])]
    update = sources["src/idf/idf_update.cpp"]
    required = update[update.index("struct LauncherRequiredBootPartition"):update.index("struct LauncherUpdateContext")]
    parts += [required, 'struct {int error=0;} ctx;\nconstexpr int LAUNCHER_UPDATE_ERROR_OK=0,LAUNCHER_UPDATE_ERROR_READ=1,LAUNCHER_UPDATE_ERROR_BAD_ARGUMENT=2,LAUNCHER_UPDATE_ERROR_WRITE=3;\n', pick("src/idf/idf_update.cpp", ["isRequiredBootPartitionLabel", "overlapsRequiredBootPartitionArea", "hasRequiredBootPartitions", "addRequiredBootPartitions", "launcherUpdateRepairPartitionTable"])]
    parts += ['#include "' + (audit / "launcher_store_test.cpp").as_posix() + '"\n']
    generated = audit / "actual_launcher.cpp"
    generated.write_text("\n".join(parts), encoding="utf-8")
    manifest["generated_sha256"] = hashlib.sha256(generated.read_bytes()).hexdigest()
    (audit / "source-manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    command = [args.compiler, "/nologo", "/std:c++17", "/EHsc", "/W4", "/D_CRT_SECURE_NO_WARNINGS", str(generated), "/Fo"+str(audit/"test.obj"), "/Fe"+str(audit/"test.exe"), "/Fd"+str(audit/"test.pdb"), "/link", "/INCREMENTAL:NO"]
    (audit / "build-command.json").write_text(json.dumps(command, indent=2) + "\n")
    with (audit / "build.log").open("wb") as log:
        build = subprocess.run(command, cwd=audit, stdout=log, stderr=subprocess.STDOUT).returncode
    run = None
    if not build:
        with (audit / "run.log").open("wb") as log:
            run = subprocess.run([str(audit/"test.exe")], cwd=audit, stdout=log, stderr=subprocess.STDOUT).returncode
    (audit / "result.json").write_text(json.dumps({"build_exit":build,"run_exit":run,"hardware_tested":False},indent=2)+"\n")
    print(str(audit))
    if build: print((audit/"build.log").read_text(errors="replace")[-12000:])
    elif run: print((audit/"run.log").read_text(errors="replace")[-12000:])
    else: print((audit/"run.log").read_text())
    raise SystemExit(build or run or 0)

if __name__ == "__main__": main()
