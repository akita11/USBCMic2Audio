// マイクとI2Sのクロック差を吸収する可変比リサンプラ (2ch float)
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define ASRC_CAP     4096          // フレーム数 (2のべき乗)
#define ASRC_TARGET  480           // 目標滞留量 = 10ms @48kHz
#define ASRC_MAX_PPM 1000.0f

typedef struct {
    float buf[ASRC_CAP][2];
    uint32_t wr, rd;               // 通し番号 (差が滞留量)
    float frac;                    // rdからの小数位置
    float fill_avg, integ, ppm;
    bool running;
    uint32_t underruns, overruns;
} asrc_t;

static inline void asrc_reset(asrc_t *a) { memset(a, 0, sizeof(*a)); }
static inline uint32_t asrc_fill(const asrc_t *a) { return a->wr - a->rd; }

static inline void asrc_push(asrc_t *a, float l, float r)
{
    if (asrc_fill(a) >= ASRC_CAP) {            // 溜まりすぎ: 古い側を捨て目標へ戻す
        a->rd = a->wr - ASRC_TARGET;
        a->overruns++;
    }
    a->buf[a->wr & (ASRC_CAP - 1)][0] = l;
    a->buf[a->wr & (ASRC_CAP - 1)][1] = r;
    a->wr++;
}

// nフレーム生成。データ不足の間は無音を出す
static inline void asrc_pull(asrc_t *a, float (*out)[2], int n)
{
    if (!a->running) {
        if (asrc_fill(a) < ASRC_TARGET) { memset(out, 0, sizeof(out[0]) * n); return; }
        a->rd = a->wr - ASRC_TARGET;
        a->fill_avg = ASRC_TARGET;
        a->frac = 0;
        a->running = true;
    }
    // 滞留量を平滑化してPI制御。滞留が多ければ少し速く読む
    a->fill_avg += 0.005f * ((float)asrc_fill(a) - a->fill_avg);
    float err = a->fill_avg - ASRC_TARGET;
    a->integ += err * 0.0005f;
    if (a->integ >  ASRC_MAX_PPM) a->integ =  ASRC_MAX_PPM;
    if (a->integ < -ASRC_MAX_PPM) a->integ = -ASRC_MAX_PPM;
    float ppm = err * 3.0f + a->integ;
    if (ppm >  ASRC_MAX_PPM) ppm =  ASRC_MAX_PPM;
    if (ppm < -ASRC_MAX_PPM) ppm = -ASRC_MAX_PPM;
    a->ppm = ppm;
    const float extra = ppm * 1e-6f;           // 比の1からのずれ

    for (int i = 0; i < n; i++) {
        if (asrc_fill(a) < 5) {                // 枯れた: 溜め直す
            memset(out[i], 0, sizeof(out[0]) * (n - i));
            a->running = false;
            a->underruns++;
            return;
        }
        const float t = a->frac;
        for (int c = 0; c < 2; c++) {          // 4点エルミート補間
            float y0 = a->buf[(a->rd)     & (ASRC_CAP - 1)][c];
            float y1 = a->buf[(a->rd + 1) & (ASRC_CAP - 1)][c];
            float y2 = a->buf[(a->rd + 2) & (ASRC_CAP - 1)][c];
            float y3 = a->buf[(a->rd + 3) & (ASRC_CAP - 1)][c];
            float c1 = 0.5f * (y2 - y0);
            float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
            float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
            out[i][c] = ((c3 * t + c2) * t + c1) * t + y1;
        }
        a->frac += extra;
        a->rd++;
        if (a->frac >= 1.0f)     { a->frac -= 1.0f; a->rd++; }
        else if (a->frac < 0.0f) { a->frac += 1.0f; a->rd--; }
    }
}
