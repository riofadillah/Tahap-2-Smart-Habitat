// Hasil export 01_train_evaluate.py (kelas: 0 = Basah, 1 = Ideal, 2 = Kering)
#pragma once
#include <math.h>

enum HabitatClass : int {
  CLASS_BASAH  = 0,
  CLASS_IDEAL  = 1,
  CLASS_KERING = 2
};

static inline const char* habitatClassName(int cls) {
  switch (cls) {
    case CLASS_BASAH:  return "Basah";
    case CLASS_IDEAL:  return "Ideal";
    case CLASS_KERING: return "Kering";
    default:           return "Unknown";
  }
}

struct SensorFeatures {
  float substrat_raw_mean;
  float substrat_raw_std;
  float substrat_raw_delta;
  float suhu_std;
  float suhu_delta;
  float rh_std;
  float rh_delta;
  float suhu_mean;
  float rh_mean;
  float vpd_kpa;
  float substrat_pct_mean;
};

static constexpr float SUBSTRAT_ADC_DRY = 480.0f;
static constexpr float SUBSTRAT_ADC_WET = 187.0f;

static inline float hitungSubstratPct(float adc_raw) {
  float pct = ((SUBSTRAT_ADC_DRY - adc_raw) / (SUBSTRAT_ADC_DRY - SUBSTRAT_ADC_WET)) * 100.0f;
  if (pct < 0.0f) return 0.0f;
  if (pct > 100.0f) return 100.0f;
  return pct;
}

static inline float hitungVpdKpa(float suhu_c, float rh_pct) {
  float es = 0.6108f * expf((17.27f * suhu_c) / (suhu_c + 237.3f));
  return es * (1.0f - (rh_pct / 100.0f));
}

// buf[0] sampel tertua, buf[2] terbaru
static inline SensorFeatures extractWindowFeatures(
    const float suhu_buf[3],
    const float rh_buf[3],
    const float sub_buf[3]) {
  SensorFeatures f;
  f.suhu_mean         = (suhu_buf[0] + suhu_buf[1] + suhu_buf[2]) / 3.0f;
  f.rh_mean           = (rh_buf[0]   + rh_buf[1]   + rh_buf[2])   / 3.0f;
  f.substrat_raw_mean = (sub_buf[0]  + sub_buf[1]  + sub_buf[2])  / 3.0f;

  float s_var = 0.0f, r_var = 0.0f, b_var = 0.0f;
  for (int i = 0; i < 3; i++) {
    float ds = suhu_buf[i] - f.suhu_mean;         s_var += ds * ds;
    float dr = rh_buf[i]   - f.rh_mean;           r_var += dr * dr;
    float db = sub_buf[i]  - f.substrat_raw_mean; b_var += db * db;
  }
  f.suhu_std         = sqrtf(s_var / 3.0f);
  f.rh_std           = sqrtf(r_var / 3.0f);
  f.substrat_raw_std = sqrtf(b_var / 3.0f);

  f.suhu_delta         = suhu_buf[2] - suhu_buf[0];
  f.rh_delta           = rh_buf[2]   - rh_buf[0];
  f.substrat_raw_delta = sub_buf[2]  - sub_buf[0];

  f.vpd_kpa           = hitungVpdKpa(f.suhu_mean, f.rh_mean);
  f.substrat_pct_mean = hitungSubstratPct(f.substrat_raw_mean);
  return f;
}

static inline int predictHabitatDecisionTree(const SensorFeatures& f) {
  if (f.substrat_raw_mean <= 320.1666f) {
    return 0;
  } else {
    if (f.substrat_raw_mean <= 452.8333f) {
      return 1;
    } else {
      return 2;
    }
  }
}

static inline int rf_tree_0(const SensorFeatures& f) {
  if (f.rh_delta <= -0.3500f) {
    if (f.substrat_raw_delta <= -4.0000f) {
      return 0;
    } else {
      if (f.rh_std <= 0.2392f) {
        return 1;
      } else {
        return 0;
      }
    }
  } else {
    if (f.substrat_raw_delta <= -2.5000f) {
      return 0;
    } else {
      if (f.substrat_raw_mean <= 452.8333f) {
        return 1;
      } else {
        return 2;
      }
    }
  }
}

static inline int rf_tree_1(const SensorFeatures& f) {
  if (f.rh_std <= 0.1330f) {
    if (f.rh_delta <= -0.0500f) {
      if (f.suhu_std <= 0.0236f) {
        return 2;
      } else {
        return 1;
      }
    } else {
      if (f.substrat_raw_delta <= -0.5000f) {
        return 2;
      } else {
        return 2;
      }
    }
  } else {
    if (f.substrat_raw_mean <= 320.6666f) {
      return 0;
    } else {
      if (f.substrat_raw_mean <= 452.8333f) {
        return 1;
      } else {
        return 2;
      }
    }
  }
}

static inline int rf_tree_2(const SensorFeatures& f) {
  if (f.substrat_raw_delta <= 0.5000f) {
    if (f.suhu_delta <= -0.0500f) {
      if (f.rh_std <= 0.1567f) {
        return 1;
      } else {
        return 0;
      }
    } else {
      if (f.suhu_std <= 0.0236f) {
        return 0;
      } else {
        return 0;
      }
    }
  } else {
    if (f.substrat_raw_mean <= 452.6667f) {
      if (f.rh_std <= 0.2122f) {
        return 1;
      } else {
        return 0;
      }
    } else {
      return 2;
    }
  }
}

static inline int rf_tree_3(const SensorFeatures& f) {
  if (f.substrat_raw_std <= 0.2357f) {
    if (f.rh_delta <= 0.3000f) {
      if (f.suhu_delta <= -0.0500f) {
        return 1;
      } else {
        return 1;
      }
    } else {
      if (f.rh_std <= 0.3387f) {
        return 0;
      } else {
        return 1;
      }
    }
  } else {
    if (f.substrat_raw_std <= 10.9000f) {
      if (f.substrat_raw_delta <= -2.5000f) {
        return 0;
      } else {
        return 0;
      }
    } else {
      return 2;
    }
  }
}

static inline int rf_tree_4(const SensorFeatures& f) {
  if (f.rh_delta <= 0.3500f) {
    if (f.substrat_raw_delta <= -3.0000f) {
      return 0;
    } else {
      if (f.substrat_raw_std <= 0.8796f) {
        return 1;
      } else {
        return 1;
      }
    }
  } else {
    if (f.suhu_delta <= -0.0500f) {
      if (f.rh_delta <= 1.0000f) {
        return 0;
      } else {
        return 0;
      }
    } else {
      if (f.substrat_raw_mean <= 315.0000f) {
        return 0;
      } else {
        return 1;
      }
    }
  }
}

static inline int rf_tree_5(const SensorFeatures& f) {
  if (f.substrat_raw_mean <= 318.8334f) {
    return 0;
  } else {
    if (f.rh_std <= 0.1523f) {
      if (f.substrat_raw_mean <= 452.3333f) {
        return 1;
      } else {
        return 2;
      }
    } else {
      if (f.substrat_raw_mean <= 452.8333f) {
        return 1;
      } else {
        return 2;
      }
    }
  }
}

static inline int rf_tree_6(const SensorFeatures& f) {
  if (f.rh_std <= 0.1330f) {
    if (f.suhu_delta <= -0.0500f) {
      if (f.rh_delta <= -0.0500f) {
        return 1;
      } else {
        return 1;
      }
    } else {
      if (f.substrat_raw_mean <= 452.5000f) {
        return 1;
      } else {
        return 2;
      }
    }
  } else {
    if (f.substrat_raw_mean <= 318.8334f) {
      return 0;
    } else {
      if (f.substrat_raw_mean <= 452.8333f) {
        return 1;
      } else {
        return 2;
      }
    }
  }
}

static inline int rf_tree_7(const SensorFeatures& f) {
  if (f.substrat_raw_mean <= 320.1666f) {
    return 0;
  } else {
    if (f.substrat_raw_mean <= 452.8333f) {
      return 1;
    } else {
      return 2;
    }
  }
}

static inline int rf_tree_8(const SensorFeatures& f) {
  if (f.substrat_raw_mean <= 318.8334f) {
    return 0;
  } else {
    if (f.rh_std <= 0.1523f) {
      if (f.substrat_raw_std <= 0.8796f) {
        return 2;
      } else {
        return 1;
      }
    } else {
      if (f.substrat_raw_delta <= 0.5000f) {
        return 1;
      } else {
        return 1;
      }
    }
  }
}

static inline int rf_tree_9(const SensorFeatures& f) {
  if (f.suhu_delta <= -0.1500f) {
    return 1;
  } else {
    if (f.suhu_std <= 0.0236f) {
      if (f.substrat_raw_mean <= 452.8333f) {
        return 1;
      } else {
        return 2;
      }
    } else {
      if (f.substrat_raw_mean <= 313.6666f) {
        return 0;
      } else {
        return 1;
      }
    }
  }
}

static inline int rf_tree_10(const SensorFeatures& f) {
  if (f.substrat_raw_mean <= 320.1666f) {
    return 0;
  } else {
    if (f.rh_std <= 0.1523f) {
      if (f.rh_delta <= -0.0500f) {
        return 1;
      } else {
        return 2;
      }
    } else {
      if (f.rh_delta <= -0.7500f) {
        return 1;
      } else {
        return 1;
      }
    }
  }
}

static inline int rf_tree_11(const SensorFeatures& f) {
  if (f.suhu_delta <= -0.0500f) {
    if (f.substrat_raw_mean <= 313.6666f) {
      return 0;
    } else {
      if (f.rh_delta <= -0.9500f) {
        return 1;
      } else {
        return 1;
      }
    }
  } else {
    if (f.rh_std <= 0.1523f) {
      if (f.rh_std <= 0.0236f) {
        return 2;
      } else {
        return 2;
      }
    } else {
      if (f.substrat_raw_mean <= 315.0000f) {
        return 0;
      } else {
        return 1;
      }
    }
  }
}

static inline int rf_tree_12(const SensorFeatures& f) {
  if (f.substrat_raw_mean <= 317.8334f) {
    return 0;
  } else {
    if (f.substrat_raw_mean <= 452.8333f) {
      return 1;
    } else {
      return 2;
    }
  }
}

static inline int rf_tree_13(const SensorFeatures& f) {
  if (f.substrat_raw_mean <= 320.1666f) {
    return 0;
  } else {
    if (f.substrat_raw_std <= 0.2357f) {
      if (f.rh_std <= 0.1523f) {
        return 2;
      } else {
        return 1;
      }
    } else {
      if (f.rh_delta <= 0.4000f) {
        return 2;
      } else {
        return 1;
      }
    }
  }
}

static inline int rf_tree_14(const SensorFeatures& f) {
  if (f.rh_std <= 0.1666f) {
    if (f.suhu_std <= 0.0236f) {
      if (f.substrat_raw_std <= 0.2357f) {
        return 2;
      } else {
        return 2;
      }
    } else {
      if (f.substrat_raw_mean <= 452.0000f) {
        return 1;
      } else {
        return 2;
      }
    }
  } else {
    if (f.substrat_raw_mean <= 320.3333f) {
      return 0;
    } else {
      if (f.substrat_raw_mean <= 452.8333f) {
        return 1;
      } else {
        return 2;
      }
    }
  }
}

static inline int predictHabitatRandomForest(const SensorFeatures& f, float* confidence_out = nullptr) {
  int votes[3] = {0, 0, 0};
  votes[rf_tree_0(f)]++;
  votes[rf_tree_1(f)]++;
  votes[rf_tree_2(f)]++;
  votes[rf_tree_3(f)]++;
  votes[rf_tree_4(f)]++;
  votes[rf_tree_5(f)]++;
  votes[rf_tree_6(f)]++;
  votes[rf_tree_7(f)]++;
  votes[rf_tree_8(f)]++;
  votes[rf_tree_9(f)]++;
  votes[rf_tree_10(f)]++;
  votes[rf_tree_11(f)]++;
  votes[rf_tree_12(f)]++;
  votes[rf_tree_13(f)]++;
  votes[rf_tree_14(f)]++;

  int best_cls = CLASS_IDEAL;
  int best_votes = -1;
  for (int c = 0; c < 3; c++) {
    if (votes[c] > best_votes) {
      best_votes = votes[c];
      best_cls = c;
    }
  }
  if (confidence_out != nullptr) *confidence_out = (float)best_votes / 15.0f;
  return best_cls;
}
