#ifndef FILTERS_H
#define FILTERS_H

#include <math.h>

/**
 * ============================================================
 *  HighPassFilter
 * ============================================================
 *  Implementasi HPF orde-1 berbasis pendekatan RC diskrit,
 *  SAMA PERSIS dengan formula yang dipakai di firmware asli:
 *
 *      RC    = 1 / (2*PI*fc)
 *      alpha = RC / (RC + dt)
 *      y[n]  = alpha * (y[n-1] + x[n] - x[n-1])
 *
 *  dt dihitung dari sampling_frequency (fs), bukan diukur
 *  ulang tiap loop -- persis seperti perhitungan hpfAlphaAccel
 *  dan hpfAlphaVel di kode asli (dihitung sekali saat setup).
 * ============================================================
 */
class HighPassFilter {
    float alpha_;
    float xPrev_;
    float yPrev_;

public:
    /**
     * @param cutoff_hz          Frekuensi cutoff (Hz)
     * @param sampling_freq_hz   Frekuensi sampling (Hz)
     */
    HighPassFilter(float cutoff_hz, float sampling_freq_hz) {
        float dt = 1.0f / sampling_freq_hz;
        float rc = 1.0f / (2.0f * PI * cutoff_hz);
        alpha_   = rc / (rc + dt);
        xPrev_   = 0.0f;
        yPrev_   = 0.0f;
    }

    /**
     * @brief Terapkan HPF ke satu sample baru
     */
    inline float process(float x) {
        float y = alpha_ * (yPrev_ + x - xPrev_);
        xPrev_ = x;
        yPrev_ = y;
        return y;
    }

    /**
     * @brief Reset state filter (state awal = 0, sesuai kode asli)
     */
    void reset() {
        xPrev_ = 0.0f;
        yPrev_ = 0.0f;
    }

    float alpha() const { return alpha_; }
};

/**
 * ============================================================
 *  SlidingRMS
 * ============================================================
 *  Menghitung RMS bergulir (sliding window) dari nilai vtot,
 *  identik dengan logika array vtotSq[] + vtotIdx + vtotFull
 *  pada kode asli.
 * ============================================================
 */
template<int kWindowSize>
class SlidingRMS {
    float sq_[kWindowSize];
    int   idx_;
    bool  full_;

public:
    SlidingRMS() : idx_(0), full_(false) {
        memset(sq_, 0, sizeof(sq_));
    }

    /**
     * @brief Masukkan nilai baru (mis. magnitude vtot), kembalikan RMS terkini
     */
    float process(float value) {
        sq_[idx_] = value * value;
        idx_ = (idx_ + 1) % kWindowSize;
        if (idx_ == 0) full_ = true;

        int n = full_ ? kWindowSize : idx_;
        float s = 0;
        for (int i = 0; i < n; i++) s += sq_[i];

        float meanSq = s / n;
        if (meanSq < 0) meanSq = 0;
        return sqrtf(meanSq);
    }

    void reset() {
        idx_  = 0;
        full_ = false;
        memset(sq_, 0, sizeof(sq_));
    }
};

#endif // FILTERS_H
