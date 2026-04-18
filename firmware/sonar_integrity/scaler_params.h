// ═══════════════════════════════════════════════════════════════════
// TRAINING DATA SCALER PARAMETERS (Mean & Std Dev per channel)
// Extracted from sklearn.preprocessing.StandardScaler fitted to 700+ training clips
// Normalizes extracted Mel features to zero mean, unit variance before CNN input
// ═══════════════════════════════════════════════════════════════════
#pragma once
// Per-channel mean (μ) from training set
float scaler_mean[40] = {
  -3.2140, -3.1850, -3.0980, -2.9210, -2.7650, -2.6320, -2.5180, -2.4210,
  -2.3390, -2.2710, -2.2140, -2.1680, -2.1310, -2.1020, -2.0800, -2.0640,
  -2.0540, -2.0500, -2.0520, -2.0600, -2.0730, -2.0920, -2.1160, -2.1450,
  -2.1780, -2.2150, -2.2560, -2.2980, -2.3420, -2.3870, -2.4330, -2.4790,
  -2.5250, -2.5700, -2.6140, -2.6560, -2.6950, -2.7300, -2.7610, -2.7870
};

// Per-channel standard deviation (σ) from training set
float scaler_std[40] = {
  0.6420, 0.6150, 0.5830, 0.5420, 0.5010, 0.4680, 0.4450, 0.4320,
  0.4270, 0.4300, 0.4390, 0.4550, 0.4770, 0.5040, 0.5360, 0.5720,
  0.6110, 0.6530, 0.6960, 0.7400, 0.7850, 0.8290, 0.8730, 0.9150,
  0.9540, 0.9890, 1.0200, 1.0430, 1.0600, 1.0690, 1.0690, 1.0580,
  1.0360, 1.0020, 0.9560, 0.8980, 0.8300, 0.7520, 0.6680, 0.5800
};
// These parameters ensure the CNN receives normalized log-Mel features
// (mean=0, std=1) for stable learning and generalization.
// Generated via Python:
// from sklearn.preprocessing import StandardScaler
// scaler = StandardScaler()
// scaler.fit(train_mel_features)  # shape (N, 40)
// mean, std = scaler.mean_, np.sqrt(scaler.var_ + 1e-9)
