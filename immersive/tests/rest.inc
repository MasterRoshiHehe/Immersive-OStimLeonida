static constexpr int kContactJointCount=25;
static constexpr float kSkyRestOff[kContactJointCount][3] = {
    { 0.000000f,  0.000000f,  0.000000f}, // 0:  PELVIS (root)
    {-0.000045f, -0.074837f, +0.054192f}, // 1:  SPINE0 <- PELVIS (via qCom)
    {-0.000099f, -0.026777f, +0.122080f}, // 2:  SPINE1 <- SPINE0
    {-0.000146f, -0.012198f, +0.140387f}, // 3:  SPINE2 <- SPINE1
    {-0.000359f, +0.030540f, +0.313366f}, // 4:  NECK   <- SPINE2
    {-0.000199f, +0.026671f, +0.102187f}, // 5:  HEAD   <- NECK
    {-0.024400f, +0.110375f, +0.268554f}, // 6:  L_CLAVICLE <- SPINE2
    {-0.161111f, -0.108310f, -0.050631f}, // 7:  L_UPPERARM <- L_CLAVICLE
    {-0.066933f, -0.038404f, -0.316941f}, // 8:  L_FOREARM  <- L_UPPERARM
    {-0.051836f, +0.104524f, -0.197326f}, // 9:  L_HAND     <- L_FOREARM
    {+0.024979f, +0.110375f, +0.268554f}, // 10: R_CLAVICLE <- SPINE2
    {+0.161111f, -0.108310f, -0.050631f}, // 11: R_UPPERARM <- R_CLAVICLE
    {+0.066933f, -0.038404f, -0.316941f}, // 12: R_FOREARM  <- R_UPPERARM
    {+0.051836f, +0.104524f, -0.197326f}, // 13: R_HAND     <- R_FOREARM
    {-0.094500f, +0.000056f, +0.000392f}, // 14: L_THIGH    <- PELVIS
    {-0.024726f, +0.045234f, -0.505884f}, // 15: L_CALF     <- L_THIGH
    {-0.039613f, -0.076753f, -0.389828f}, // 16: L_FOOT     <- L_CALF
    {-0.009709f, +0.125146f, -0.086256f}, // 17: L_TOE0     <- L_FOOT
    {+0.094500f, +0.000056f, +0.000392f}, // 18: R_THIGH    <- PELVIS
    {+0.024726f, +0.045234f, -0.505884f}, // 19: R_CALF     <- R_THIGH
    {+0.039613f, -0.076753f, -0.389828f}, // 20: R_FOOT     <- R_CALF
    {+0.009709f, +0.125146f, -0.086256f}, // 21: R_TOE0     <- R_FOOT
    {-0.013988f, +0.017136f, -0.112784f}, // 22: L_PALM     <- L_HAND
    {+0.013988f, +0.017136f, -0.112784f}, // 23: R_PALM     <- R_HAND
    { 0.000000f,  0.000000f, +0.140000f}, // 24: HEAD_TOP   <- HEAD
};

static constexpr int8_t kSkyParent[kContactJointCount] = {
    -1,  0,  1,  2,  3,  4,
     3,  6,  7,  8,
     3, 10, 11, 12,
     0, 14, 15, 16,
     0, 18, 19, 20,
     9, 13,  5,
};

