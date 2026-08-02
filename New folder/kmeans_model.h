// Model K-means baseline (suhu, v_rms) - auto-generated
// Fitur input: stable_c (C), v_rms_mm_s (mm/s)
#ifndef KMEANS_MODEL_H
#define KMEANS_MODEL_H

// #define KM_K 2
// #define KM_NFEAT 2
// const float KM_THRESHOLD = 3.5924f;

// const float KM_MEAN[2] = {30.885503f, 1.080947f};
// const float KM_STD[2]  = {0.231303f, 0.074931f};

// const float KM_CENTROIDS[2][2] = {
//   {0.493081f, -0.015949f},
//   {-1.655053f, 0.053533f},
// };

#define KM_K 2
#define KM_NFEAT 2
const float KM_THRESHOLD = 3.5924f;   // tetap

const float KM_MEAN[2] = {30.885503f, 1.080947f};
const float KM_STD[2]  = {2.000000f,  0.074931f};   // <-- suhu dilonggarkan

const float KM_CENTROIDS[2][2] = {
  {0.057026f, -0.015949f},
  {-0.191410f, 0.053533f},
};

#endif