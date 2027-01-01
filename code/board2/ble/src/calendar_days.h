#ifndef HM42_CALENDAR_DAYS_H
#define HM42_CALENDAR_DAYS_H

// Hong Kong Observatory Gregorian-Lunar Calendar Conversion Tables, UTC+8.
// https://www.hko.gov.hk/en/gts/time/calendar/text/files/T2025e.txt
// T2025e.txt through T2051e.txt. Each term varies by at most one day here.
// Each row stores 24 one-bit offsets from the earliest dates, LSB first.
static const char *solar_term(unsigned y, unsigned m, unsigned d)
{
    static const char names[24][7] = {
        "小寒","大寒","立春","雨水","惊蛰","春分","清明","谷雨",
        "立夏","小满","芒种","夏至","小暑","大暑","立秋","处暑",
        "白露","秋分","寒露","霜降","立冬","小雪","大雪","冬至"
    };
    static const unsigned char first[24] = {
        5,19,3,18,5,20,4,19,5,20,5,20,6,22,7,22,7,22,7,23,7,21,6,21
    };
    static const unsigned char shifts[27][3] = {
        {0x82,0x9a,0x66}, // 2025
        {0xc6,0xba,0xe6}, // 2026
        {0xfe,0xff,0xe7}, // 2027
        {0x0f,0x08,0x24}, // 2028
        {0x82,0x9a,0x66}, // 2029
        {0xc6,0xba,0xe6}, // 2030
        {0xfe,0xff,0xe7}, // 2031
        {0x0f,0x08,0x24}, // 2032
        {0x82,0x9a,0x66}, // 2033
        {0xc6,0xba,0xe6}, // 2034
        {0xfe,0xbe,0xe7}, // 2035
        {0x0f,0x08,0x24}, // 2036
        {0x82,0x9a,0x66}, // 2037
        {0xc6,0xba,0xe6}, // 2038
        {0xfe,0xbe,0xe7}, // 2039
        {0x0f,0x08,0x24}, // 2040
        {0x82,0x98,0x64}, // 2041
        {0x86,0xba,0xe6}, // 2042
        {0xfe,0xbe,0xe7}, // 2043
        {0x0f,0x08,0x20}, // 2044
        {0x02,0x98,0x64}, // 2045
        {0x86,0x9a,0xe6}, // 2046
        {0xfe,0xbe,0xe7}, // 2047
        {0x0f,0x00,0x00}, // 2048
        {0x00,0x08,0x64}, // 2049
        {0x82,0x9a,0xe6}, // 2050
        {0xce,0xbe,0xe6}, // 2051
    };
    if (y < 2025 || y > 2051 || m < 1 || m > 12) return 0;
    unsigned i = (m - 1) * 2 + (d > 15);
    unsigned add = (shifts[y - 2025][i >> 3] >> (i & 7)) & 1;
    return d == first[i] + add ? names[i] : 0;
}

// State Council General Office, annual arrangements (including adjusted weekends):
// 2025 国办发明电〔2024〕12号 https://www.gov.cn/zhengce/content/202411/content_6986382.htm
// 2026 国办发明电〔2025〕7号  https://www.gov.cn/zhengce/content/202511/content_7047090.htm
// 2027 国办发明电〔2026〕10号 https://www.gov.cn/zhengce/content/202611/content_7085101.htm
// Rows: year minus 2000, month, first day, last day inclusive.
// A zero last day denotes a single make-up workday. Unlisted years have no marks.
static int day_off(unsigned y, unsigned m, unsigned d)
{
    static const unsigned char days[][4] = {
        {25,1,1,1}, {25,1,26,0}, {25,1,28,31}, {25,2,1,4}, {25,2,8,0},
        {25,4,4,6}, {25,4,27,0}, {25,5,1,5}, {25,5,31,31}, {25,6,1,2},
        {25,9,28,0}, {25,10,1,8}, {25,10,11,0},

        {26,1,1,3}, {26,1,4,0}, {26,2,14,0}, {26,2,15,23}, {26,2,28,0},
        {26,4,4,6}, {26,5,1,5}, {26,5,9,0}, {26,6,19,21}, {26,9,20,0},
        {26,9,25,27}, {26,10,1,7}, {26,10,10,0},

        {27,1,1,3}, {27,1,31,0}, {27,2,5,13}, {27,2,14,0}, {27,4,3,5},
        {27,5,1,5}, {27,5,8,0}, {27,6,9,9}, {27,9,15,15}, {27,9,26,0},
        {27,10,1,7}, {27,10,9,0}
    };
    for (unsigned i = 0; i < sizeof(days) / sizeof(days[0]); ++i) {
        const unsigned char *p = days[i];
        if (p[0] != y - 2000 || p[1] != m) continue;
        if (d >= p[2] && d <= p[3]) return 1;
        if (!p[3] && d == p[2]) return -1;
    }
    return 0;
}

#endif
