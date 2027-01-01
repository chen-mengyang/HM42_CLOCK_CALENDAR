"""Exercise calendar_days.h on Cortex-M0 (Unicorn). No network or board needed."""
from calendar import monthrange
from datetime import date, timedelta
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from unicorn import Uc, UC_ARCH_ARM, UC_MODE_MCLASS, UC_MODE_THUMB
from unicorn.arm_const import (UC_ARM_REG_SP, UC_ARM_REG_PC, UC_ARM_REG_LR,
                               UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)

HERE = Path(__file__).resolve().parent
GCC = "C:/Program Files (x86)/GNU Arm Embedded Toolchain/10 2021.10/bin/arm-none-eabi-"
TERMS = "小寒 大寒 立春 雨水 惊蛰 春分 清明 谷雨 立夏 小满 芒种 夏至 小暑 大暑 立秋 处暑 白露 秋分 寒露 霜降 立冬 小雪 大雪 冬至".split()

# Hong Kong Observatory T{year}e.txt day-of-month fields in chronological order.
# https://www.hko.gov.hk/en/gts/time/calendar/text/files/T2025e.txt
HKO = [
    "052003180520042005210521072207230723082307220721",  # 2025
    "052004180520052005210521072307230723082307220722",  # 2026
    "052004190621052006210621072308230823082307220722",  # 2027
    "062004190520041905200521062207220722082307220621",  # 2028
    "052003180520042005210521072207230723082307220721",  # 2029
    "052004180520052005210521072307230723082307220722",  # 2030
    "052004190621052006210621072308230823082307220722",  # 2031
    "062004190520041905200521062207220722082307220621",  # 2032
    "052003180520042005210521072207230723082307220721",  # 2033
    "052004180520052005210521072307230723082307220722",  # 2034
    "052004190621052005210621072307230823082307220722",  # 2035
    "062004190520041905200521062207220722082307220621",  # 2036
    "052003180520042005210521072207230723082307220721",  # 2037
    "052004180520052005210521072307230723082307220722",  # 2038
    "052004190621052005210621072307230823082307220722",  # 2039
    "062004190520041905200521062207220722082307220621",  # 2040
    "052003180520042005200521072207230722082307220721",  # 2041
    "052004180520042005210521072307230723082307220722",  # 2042
    "052004190621052005210621072307230823082307220722",  # 2043
    "062004190520041905200521062207220722072307220621",  # 2044
    "052003180520041905200521072207230722082307220721",  # 2045
    "052004180520042005210521072207230723082307220722",  # 2046
    "052004190621052005210621072307230823082307220722",  # 2047
    "062004190520041905200520062207220722072307210621",  # 2048
    "051903180520041905200521062207220722082307220721",  # 2049
    "052003180520042005210521072207230723082307220722",  # 2050
    "052004190520052005210621072307230723082307220722",  # 2051
]

# State Council annual notices cited by calendar_days.h, as start date + duration.
REST = {
    2025: [(101, 1), (128, 8), (404, 3), (501, 5), (531, 3), (1001, 8)],
    2026: [(101, 3), (215, 9), (404, 3), (501, 5), (619, 3), (925, 3), (1001, 7)],
    2027: [(101, 3), (205, 9), (403, 3), (501, 5), (609, 1), (915, 1), (1001, 7)],
}
WORK = {
    2025: [126, 208, 427, 928, 1011],
    2026: [104, 214, 228, 509, 920, 1010],
    2027: [131, 214, 508, 926, 1009],
}


def probe_image():
    source = """
#include "calendar_days.h"
__attribute__((section(".isr_vector")))
const char *Reset_Handler(unsigned y, unsigned m, unsigned d, int *off) {
    *off = day_off(y, m, d);
    return solar_term(y, m, d);
}
"""
    with TemporaryDirectory() as tmp:
        elf, binary = Path(tmp) / "days.elf", Path(tmp) / "days.bin"
        subprocess.run([GCC+"gcc", "-mcpu=cortex-m0", "-mthumb", "-Os", "-nostdlib",
                        "-Wall", "-Wextra", "-Werror", "-I", HERE / "src",
                        "-T", HERE / "../calendar/calendar.ld", "-x", "c", "-", "-o", elf],
                       check=True, input=source.encode("ascii"))
        subprocess.run([GCC+"objcopy", "-O", "binary", elf, binary], check=True)
        return binary.read_bytes()


def test_days():
    image = probe_image()
    assert len(image) <= 1024
    base, stop, result = 0x07fc0000, 0x07fc7ff0, 0x07fc7000
    cpu = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
    cpu.mem_map(base, 0x8000)
    cpu.mem_write(base, image)

    def probe(y, m, d):
        cpu.reg_write(UC_ARM_REG_SP, stop)
        cpu.reg_write(UC_ARM_REG_LR, stop | 1)
        cpu.reg_write(UC_ARM_REG_R0, y)
        cpu.reg_write(UC_ARM_REG_R1, m)
        cpu.reg_write(UC_ARM_REG_R2, d)
        cpu.reg_write(UC_ARM_REG_R3, result)
        cpu.emu_start(base | 1, stop, count=5000)
        assert cpu.reg_read(UC_ARM_REG_PC) == stop
        ptr = cpu.reg_read(UC_ARM_REG_R0)
        term = None
        if ptr:
            raw = bytes(cpu.mem_read(ptr, 7))
            assert raw[-1] == 0
            term = raw[:6].decode("utf-8")
        return term, int.from_bytes(cpu.mem_read(result, 4), "little", signed=True)

    terms, shifts = {}, {}
    for year, days in enumerate(HKO, 2025):
        for i, name in enumerate(TERMS):
            terms[date(year, i//2 + 1, int(days[i*2:i*2+2]))] = name
    for year, ranges in REST.items():
        for start, length in ranges:
            for i in range(length):
                shifts[date(year, start//100, start%100) + timedelta(days=i)] = 1
        for day in WORK[year]:
            shifts[date(year, day//100, day%100)] = -1
    assert len(terms) == 648
    checked = 0
    for y in range(2024, 2053):
        for m in range(1, 13):
            for d in range(1, monthrange(y, m)[1]+1):
                today = date(y, m, d)
                expected = terms.get(today), shifts.get(today, 0)
                actual = probe(y, m, d)
                assert actual == expected, (today, expected, actual)
                checked += 1
    for m, d in [(0, 1), (13, 1), (1, 0), (2, 29), (10, 32)]:
        assert probe(2027, m, d) == (None, 0)
    print(f"PASS: {len(image)} bytes including probe, {checked} dates, "
          f"{len(terms)} solar terms, {len(shifts)} special dates")


if __name__ == "__main__":
    test_days()
