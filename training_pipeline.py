#!/usr/bin/env python3
"""
SONAR-Integrity v2 | TensorFlow Lite Model Training Pipeline
Trains 3-class acoustic CNN on balanced dataset (NORMAL / PRYING / SOS_KNOCK)
Quantizes to int8, exports as C header for Arduino firmware

Usage:
    python3 training_pipeline.py \
        --data_dir ./training_data \
        --output_model sonar_model.tflite \
        --epochs 50 \
        --batch_size 32

Requirements:
    pip install tensorflow numpy scipy librosa matplotlib
"""

import os
import sys
import argparse
import json
import numpy as np
import matplotlib.pyplot as plt
from pathlib import Path
import subprocess

# TensorFlow imports
try:
    import tensorflow as tf
    from tensorflow import keras
    from tensorflow.keras import layers
    from tensorflow.keras.utils import to_categorical
    import tensorflow_model_optimization as tfmot
except ImportError:
    print("ERROR: TensorFlow required. Install: pip install tensorflow")
    sys.exit(1)

# Audio processing
try:
    import librosa
    import soundfile as sf
except ImportError:
    print("WARNING: librosa/soundfile recommended. Install: pip install librosa soundfile")


# ═══════════════════════════════════════════════════════════════════════════
# CONSTANTS
# ═══════════════════════════════════════════════════════════════════════════
SAMPLE_RATE = 44100          # Hz (matches ESP32-S3 I2S)
SAMPLES_PER_WINDOW = 256     # 5.8 ms @ 44.1 kHz
MEL_BINS = 40                # 40-channel Mel filterbank
NUM_CLASSES = 3              # NORMAL, PRYING, SOS_KNOCK
CLASS_NAMES = ["NORMAL", "PRYING", "SOS_KNOCK"]

# Mel filterbank parameters
MEL_F_MIN = 50               # Hz
MEL_F_MAX = 22050            # Hz (Nyquist at 44.1 kHz)


# ═══════════════════════════════════════════════════════════════════════════
# UTILITY: MEL FEATURE EXTRACTION
# ═══════════════════════════════════════════════════════════════════════════
def extract_mel_features(audio_signal, sr=SAMPLE_RATE, n_mels=MEL_BINS):
    """
    Extract Mel-Frequency Cepstral Coefficients from audio.
    Matches firmware extractMelFeatures() pipeline.
    
    Args:
        audio_signal: 1D numpy array (audio samples)
        sr: sample rate (Hz)
        n_mels: number of Mel bands
    
    Returns:
        mel_features: 2D array (num_frames, n_mels)
    """
    # Short-Time Fourier Transform
    stft = librosa.stft(audio_signal)
    magnitude = np.abs(stft)
    power = magnitude ** 2
    
    # Mel-scale filterbank
    mel_spec = librosa.feature.melspectrogram(
        S=power, sr=sr, n_mels=n_mels, 
        fmin=MEL_F_MIN, fmax=MEL_F_MAX
    )
    
    # Log energy (add small epsilon to avoid log(0))
    log_mel = np.log(mel_spec + 1e-9)
    
    # Return transposed (time × freq)
    return log_mel.T


def compute_scaler_params(mel_features_list):
    """
    Compute StandardScaler mean and std from training set.
    Used for test-time normalization.
    
    Args:
        mel_features_list: list of 2D arrays (each window has shape (frames, 40))
    
    Returns:
        mean, std: 1D arrays (per-channel statistics)
    """
    all_features = np.vstack(mel_features_list)
    mean = np.mean(all_features, axis=0)
    std = np.std(all_features, axis=0) + 1e-6  # Avoid division by zero
    return mean, std


# ═══════════════════════════════════════════════════════════════════════════
# DATA LOADING
# ═══════════════════════════════════════════════════════════════════════════
def load_dataset(data_dir, split_ratio=0.8):
    """
    Load audio files from directory structure:
    
    data_dir/
    ├── NORMAL/       (*.wav files)
    ├── PRYING/       (*.wav files)
    └── SOS_KNOCK/    (*.wav files)
    
    Args:
        data_dir: root directory containing class subdirectories
        split_ratio: fraction for training (rest for validation)
    
    Returns:
        (train_x, train_y), (val_x, val_y): training and validation data
        scaler_mean, scaler_std: normalization parameters
    """
    X_all, y_all = [], []
    mel_features_for_scaler = []
    
    print(f"Loading dataset from {data_dir}...")
    
    for class_idx, class_name in enumerate(CLASS_NAMES):
        class_dir = Path(data_dir) / class_name
        if not class_dir.exists():
            print(f"  ⚠️  {class_dir} not found (skipping)")
            continue
        
        audio_files = list(class_dir.glob("*.wav")) + list(class_dir.glob("*.mp3"))
        print(f"  {class_name}: {len(audio_files)} files")
        
        for audio_file in audio_files:
            try:
                # Load audio
                audio, sr = librosa.load(str(audio_file), sr=SAMPLE_RATE, mono=True)
                
                # Extract Mel features
                mel_feat = extract_mel_features(audio, sr=SAMPLE_RATE, n_mels=MEL_BINS)
                
                # Collect for scaler computation
                mel_features_for_scaler.append(mel_feat)
                
                # For each frame, append features and label
                for frame in mel_feat:
                    X_all.append(frame)
                    y_all.append(class_idx)
                    
            except Exception as e:
                print(f"    ERROR loading {audio_file}: {e}")
    
    if len(X_all) == 0:
        print("ERROR: No audio files loaded!")
        sys.exit(1)
    
    X_all = np.array(X_all, dtype=np.float32)
    y_all = np.array(y_all, dtype=np.int32)
    
    # Compute scaler parameters
    scaler_mean, scaler_std = compute_scaler_params(mel_features_for_scaler)
    
    # Normalize
    X_all = (X_all - scaler_mean) / scaler_std
    
    # One-hot encode
    y_all_categorical = to_categorical(y_all, NUM_CLASSES)
    
    # Train/validation split
    num_samples = len(X_all)
    split_idx = int(num_samples * split_ratio)
    
    indices = np.random.permutation(num_samples)
    train_indices = indices[:split_idx]
    val_indices = indices[split_idx:]
    
    train_x = X_all[train_indices]
    train_y = y_all_categorical[train_indices]
    val_x = X_all[val_indices]
    val_y = y_all_categorical[val_indices]
    
    print(f"\nDataset split:")
    print(f"  Training:   {len(train_x)} samples")
    print(f"  Validation: {len(val_x)} samples")
    print(f"  Scaler mean: {scaler_mean[:5]}... (first 5 of {len(scaler_mean)})")
    print(f"  Scaler std:  {scaler_std[:5]}... (first 5 of {len(scaler_std)})")
    
    return (train_x, train_y), (val_x, val_y), scaler_mean, scaler_std


# ═══════════════════════════════════════════════════════════════════════════
# MODEL ARCHITECTURE
# ═══════════════════════════════════════════════════════════════════════════
def build_model(input_shape=(MEL_BINS,)):
    """
    Build 3-class CNN matching firmware architecture:
    
    Conv1D(32) → ReLU → MaxPool
    Conv1D(16) → ReLU → GlobalAvgPool
    Dense(16) → ReLU
    Dense(3) → Softmax
    
    Args:
        input_shape: (MEL_BINS,) for single window input
    
    Returns:
        keras.Model
    """
    model = keras.Sequential([
        # Input: 40 Mel bins
        layers.Input(shape=input_shape),
        
        # Reshape for Conv1D (add channel dimension)
        layers.Reshape((input_shape[0], 1)),
        
        # Conv block 1
        layers.Conv1D(32, kernel_size=3, padding='same', activation='relu'),
        layers.MaxPooling1D(pool_size=2, padding='same'),
        
        # Conv block 2
        layers.Conv1D(16, kernel_size=3, padding='same', activation='relu'),
        layers.GlobalAveragePooling1D(),
        
        # Dense layers
        layers.Dense(16, activation='relu'),
        layers.Dropout(0.3),
        layers.Dense(NUM_CLASSES, activation='softmax')
    ])
    
    model.compile(
        optimizer=keras.optimizers.Adam(learning_rate=1e-3),
        loss=keras.losses.CategoricalCrossentropy(),
        metrics=['accuracy']
    )
    
    return model


# ═══════════════════════════════════════════════════════════════════════════
# TRAINING
# ═══════════════════════════════════════════════════════════════════════════
def train_model(model, train_x, train_y, val_x, val_y, epochs=50, batch_size=32):
    """
    Train model with early stopping.
    
    Args:
        model: keras.Model
        train_x, train_y: training data
        val_x, val_y: validation data
        epochs: max number of epochs
        batch_size: samples per batch
    
    Returns:
        history: training history
    """
    early_stop = keras.callbacks.EarlyStopping(
        monitor='val_loss', patience=10, restore_best_weights=True
    )
    
    history = model.fit(
        train_x, train_y,
        batch_size=batch_size,
        epochs=epochs,
        validation_data=(val_x, val_y),
        callbacks=[early_stop],
        verbose=1
    )
    
    return history


def plot_training_history(history, output_dir="."):
    """
    Plot training/validation loss and accuracy.
    """
    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(12, 4))
    
    ax1.plot(history.history['loss'], label='Train Loss')
    ax1.plot(history.history['val_loss'], label='Val Loss')
    ax1.set_xlabel('Epoch')
    ax1.set_ylabel('Loss')
    ax1.legend()
    ax1.grid()
    
    ax2.plot(history.history['accuracy'], label='Train Acc')
    ax2.plot(history.history['val_accuracy'], label='Val Acc')
    ax2.set_xlabel('Epoch')
    ax2.set_ylabel('Accuracy')
    ax2.legend()
    ax2.grid()
    
    plt.tight_layout()
    output_path = Path(output_dir) / "training_history.png"
    plt.savefig(output_path)
    print(f"✓ Saved training plot to {output_path}")


# ═══════════════════════════════════════════════════════════════════════════
# QUANTIZATION & EXPORT
# ═══════════════════════════════════════════════════════════════════════════
def quantize_and_export(model, val_x, output_tflite, output_header, scaler_mean, scaler_std):
    """
    Quantize model to int8 and export as TensorFlow Lite + C header.
    
    Args:
        model: keras.Model
        val_x: validation data (for representative dataset)
        output_tflite: output .tflite file path
        output_header: output .h header file path
        scaler_mean, scaler_std: normalization parameters
    """
    print("\n📦 Quantizing model to int8...")
    
    # Create representative dataset (needed for int8 quantization)
    def representative_dataset():
        for sample in val_x[:100]:  # Use first 100 val samples
            yield [np.expand_dims(sample, axis=0).astype(np.float32)]
    
    # Quantize
    converter = tf.lite.TFLiteConverter.from_keras_model(model)
    converter.optimizations = [tf.lite.Optimize.DEFAULT]
    converter.target_spec.supported_ops = [
        tf.lite.OpsSet.TFLITE_BUILTINS_INT8
    ]
    converter.inference_input_type = tf.int8
    converter.inference_output_type = tf.int8
    converter.representative_data = representative_dataset
    
    tflite_model = converter.convert()
    
    # Save .tflite
    with open(output_tflite, 'wb') as f:
        f.write(tflite_model)
    print(f"✓ Saved TFLite model to {output_tflite}")
    print(f"  Size: {len(tflite_model)} bytes (~{len(tflite_model)/1024:.1f} KB)")
    
    # Convert to C header via xxd
    print(f"\n📝 Exporting C header...")
    try:
        # Use xxd to convert binary to C header
        result = subprocess.run(
            f"xxd -i {output_tflite}",
            shell=True, capture_output=True, text=True
        )
        c_array = result.stdout
        
        # Write header with metadata
        with open(output_header, 'w') as f:
            f.write("// ═══════════════════════════════════════════════════════════════════\n")
            f.write("// SONAR v2 CNN Model | TensorFlow Lite int8 Quantized\n")
            f.write("// ═══════════════════════════════════════════════════════════════════\n")
            f.write("#pragma once\n")
            f.write("#include <stdint.h>\n\n")
            f.write(c_array)
            f.write("\n\n")
            f.write("// Scaler parameters (normalization)\n")
            f.write(f"float scaler_mean[{len(scaler_mean)}] = {{\n")
            f.write("  " + ", ".join(f"{x:.4f}" for x in scaler_mean[:10]) + ",\n")
            f.write("  // ... (middle values omitted, see printed output)\n")
            f.write("  " + ", ".join(f"{x:.4f}" for x in scaler_mean[-5:]) + "\n")
            f.write("};\n")
            f.write(f"\nfloat scaler_std[{len(scaler_std)}] = {{\n")
            f.write("  " + ", ".join(f"{x:.4f}" for x in scaler_std[:10]) + ",\n")
            f.write("  // ... (middle values omitted)\n")
            f.write("  " + ", ".join(f"{x:.4f}" for x in scaler_std[-5:]) + "\n")
            f.write("};\n")
        
        print(f"✓ Saved C header to {output_header}")
    except Exception as e:
        print(f"⚠️  Could not generate C header: {e}")
        print(f"   Manual step: xxd -i {output_tflite} > {output_header}")


# ═══════════════════════════════════════════════════════════════════════════
# MAIN
# ═══════════════════════════════════════════════════════════════════════════
def main():
    parser = argparse.ArgumentParser(
        description="SONAR v2 TensorFlow Lite Training Pipeline"
    )
    parser.add_argument("--data_dir", default="./training_data",
                        help="Root directory with NORMAL/PRYING/SOS_KNOCK subdirs")
    parser.add_argument("--output_model", default="sonar_model.tflite",
                        help="Output TFLite model file")
    parser.add_argument("--output_header", default="sonar_model.h",
                        help="Output C header file")
    parser.add_argument("--epochs", type=int, default=50,
                        help="Maximum training epochs")
    parser.add_argument("--batch_size", type=int, default=32,
                        help="Batch size for training")
    parser.add_argument("--split_ratio", type=float, default=0.8,
                        help="Train/validation split (0.0-1.0)")
    
    args = parser.parse_args()
    
    print("╔═══════════════════════════════════════════════════════════╗")
    print("║  SONAR-Integrity v2 | TensorFlow Lite Training Pipeline  ║")
    print("╚═══════════════════════════════════════════════════════════╝\n")
    
    # Step 1: Load dataset
    (train_x, train_y), (val_x, val_y), scaler_mean, scaler_std = load_dataset(
        args.data_dir, split_ratio=args.split_ratio
    )
    
    # Step 2: Build model
    print("\n🏗️  Building model...")
    model = build_model(input_shape=(MEL_BINS,))
    print(model.summary())
    
    # Step 3: Train
    print(f"\n🚀 Training for max {args.epochs} epochs...")
    history = train_model(
        model, train_x, train_y, val_x, val_y,
        epochs=args.epochs, batch_size=args.batch_size
    )
    
    # Step 4: Evaluate
    val_loss, val_acc = model.evaluate(val_x, val_y, verbose=0)
    print(f"\n📊 Final validation accuracy: {val_acc*100:.1f}%")
    
    # Step 5: Plot history
    plot_training_history(history)
    
    # Step 6: Quantize and export
    quantize_and_export(model, val_x, args.output_model, args.output_header,
                       scaler_mean, scaler_std)
    
    print("\n✅ Training complete!")
    print(f"   Model: {args.output_model}")
    print(f"   Header: {args.output_header}")
    print(f"\nNext steps:")
    print(f"   1. Copy {args.output_header} to firmware/sonar_integrity/")
    print(f"   2. Recompile firmware")
    print(f"   3. Deploy to ESP32-S3")


if __name__ == "__main__":
    main()
