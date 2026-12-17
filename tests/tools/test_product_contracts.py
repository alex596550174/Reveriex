"""产品源码约束 / Product source contracts."""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[2]
# 忽略注释和字符串，保留换行。 / Skip comments and literals, keeping line numbers.
NON_CODE = re.compile(r"""//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'""", re.S)
FORBIDDEN = re.compile(
    r"\b(?:read_pico_pmu_vcom_set|sy7636a_set_(?:vcom(?:_manual)?|vldo|discharge|poweron_delay)"
    r"|nvs_flash_erase(?:_partition(?:_ptr)?)?|read_pico_sd_format|esp_littlefs_format)\s*\("
    r"|\bnvs_set_\w+\s*\([^;]*?\bvcom\b"
    r"|\bformat_if_mount_failed\s*=(?!=)(?!\s*\b(?:false|0)\s*[,};])"
)


def violations(text):
    code = NON_CODE.sub(lambda m: " " + "\n" * m[0].count("\n"), text)
    for match in FORBIDDEN.finditer(code):
        yield code.count("\n", 0, match.start()) + 1, match[0].strip()


class ProductContracts(unittest.TestCase):
    def test_product_storage_and_panel_calls(self):
        roots = [ROOT / "main", *(ROOT / "components").glob("pn_*")]
        for root in roots:
            for path in root.rglob("*"):
                if path.suffix not in {".c", ".h", ".cpp", ".hpp"} or "vendor" in path.parts:
                    continue
                for line, call in violations(path.read_text(encoding="utf8")):
                    self.fail(f"{path.relative_to(ROOT)}:{line}: {call}")

    def test_scanner(self):
        self.assertEqual(list(violations(
            '/* nvs_flash_erase(); */ "read_pico_sd_format()" // system\n'
            '.format_if_mount_failed = false, cfg.format_if_mount_failed == true;'
        )), [])
        for text in ("nvs_set_i32(h, key, vcom);", "nvs_flash_erase_partition (p);", "read_pico_sd_format();",
                     "sy7636a_set_poweron_delay(h,1,2,3,4);", "read_pico_pmu_vcom_set\n(900);",
                     ".format_if_mount_failed = true,", "cfg.format_if_mount_failed = flag;"):
            with self.subTest(text=text):
                self.assertTrue(list(violations(text)))

    def test_brand(self):
        header = ROOT / "components/pn_core/include/pn_brand.h"
        self.assertEqual(re.findall(r'^\s*#define\s+PN_BRAND_NAME\s+"([^"]*)"',
                                    header.read_text(encoding="utf8"), re.M), ["Reveriex"])
