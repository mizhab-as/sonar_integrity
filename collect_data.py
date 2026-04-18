#!/usr/bin/env python3
"""
SONAR-Integrity v2 | Audio Data Collection Tool
Records training samples from serial port (ESP32-S3 with INMP441)
Categorizes into NORMAL / PRYING / SOS_KNOCK for model training

Usage:
    python3 collect_data.py \
        --port /dev/ttyUSB0 \
        --baud 115200 \
        --output_dir ./training_data \
        --duration 5

Workflow:
    1. Device sends raw PCM audio over serial (int32 samples)
    2. Script captures 5-second chunks
    3. User labels as NORMAL / PRYING / SOS_KNOCK
    4. Files saved to training_data/{CLASS}/{timestamp}.wav
"""

import os
import sys
import argparse
import serial
import numpy as np
import wave
from pathlib import Path
from datetime import datetime
import struct
import time


# ═══════════════════════════════════════════════════════════════════════════
# CONFIGURATION
# ═══════════════════════════════════════════════════════════════════════════
SAMPLE_RATE = 44100          # Hz (matches ESP32-S3 I2S)
CHANNELS = 1                 # Mono
SAMPLE_WIDTH = 4             # 32-bit int
CLASS_NAMES = ["NORMAL", "PRYING", "SOS_KNOCK"]


# ═══════════════════════════════════════════════════════════════════════════
# SERIAL COMMUNICATION
# ═══════════════════════════════════════════════════════════════════════════
def connect_device(port, baud=115200, timeout=5):
    """
    Connect to ESP32-S3 serial port.
    
    Args:
        port: COM port (e.g., /dev/ttyUSB0, COM3)
        baud: baud rate (115200)
        timeout: conn timeout (seconds)
    
    Returns:
        serial.Serial object
    """
    try:
        ser = serial.Serial(port, baud, timeout=timeout)
        print(f"✓ Connected to {port} @ {baud} baud")
        time.sleep(2)  # Wait for device to initialize
        return ser
    except Exception as e:
        print(f"ERROR: Could not open {port}: {e}")
        sys.exit(1)


def read_audio_chunk(ser, num_samples=256*100, timeout=10):
    """
    Read audio chunk from serial port.
    
    Device firmware should output raw int32 samples (4 bytes each).
    This reads num_samples, converting to float32 range [-1, 1].
    
    Args:
        ser: serial.Serial object
        num_samples: number of int32 samples to read
        timeout: read timeout (seconds)
    
    Returns:
        np.array of float32 audio samples, or None on timeout
    """
    print(f"  Waiting for {num_samples} samples ({num_samples/SAMPLE_RATE:.1f} sec)...")
    
    bytes_needed = num_samples * SAMPLE_WIDTH
    bytes_read = 0
    buffer = b''
    start_time = time.time()
    
    while bytes_read < bytes_needed:
        if time.time() - start_time > timeout:
            print(f"  ⚠️  Timeout: only {bytes_read}/{bytes_needed} bytes received")
            return None
        
        try:
            chunk = ser.read(min(1024, bytes_needed - bytes_read))
            if chunk:
                buffer += chunk
                bytes_read += len(chunk)
                progress = bytes_read / bytes_needed * 100
                print(f"    [{progress:.0f}%] {bytes_read} / {bytes_needed} bytes", end='\r')
        except serial.SerialException as e:
            print(f"  Serial error: {e}")
            return None
    
    print()
    
    # Convert bytes to int32 samples
    samples = struct.unpack(f'<{num_samples}i', buffer[:bytes_needed])
    
    # Convert to float32 [-1, 1] range (assuming 16-bit range at 32-bit)
    audio_float = np.array(samples, dtype=np.float32) / (2**31)
    audio_float = np.clip(audio_float, -1.0, 1.0)
    
    return audio_float


# ═══════════════════════════════════════════════════════════════════════════
# FILE MANAGEMENT
# ═══════════════════════════════════════════════════════════════════════════
def save_wav(audio_data, filename, sr=SAMPLE_RATE, channels=CHANNELS, sample_width=2):
    """
    Save audio to WAV file.
    
    Args:
        audio_data: np.array of float32 samples [-1, 1]
        filename: output file path
        sr: sample rate (Hz)
        channels: number of channels
        sample_width: bytes per sample (2 for 16-bit)
    """
    # Convert float32 to int16
    int_data = (audio_data * 32767).astype(np.int16)
    
    with wave.open(filename, 'wb') as wav_file:
        wav_file.setnchannels(channels)
        wav_file.setsampwidth(sample_width)
        wav_file.setframerate(sr)
        wav_file.writeframes(int_data.tobytes())
    
    print(f"  ✓ Saved to {filename}")


def get_class_label(num_samples=3):
    """
    Prompt user to label audio sample.
    
    Returns:
        class_name (str): NORMAL, PRYING, or SOS_KNOCK
    """
    print("\n" + "="*50)
    print("LABEL THIS SAMPLE")
    print("="*50)
    
    for i, class_name in enumerate(CLASS_NAMES, 1):
        print(f"  {i}. {class_name}")
    
    while True:
        try:
            choice = input(f"\nEnter choice (1-{num_samples}): ").strip()
            choice_idx = int(choice) - 1
            if 0 <= choice_idx < num_samples:
                return CLASS_NAMES[choice_idx]
            else:
                print(f"  ⚠️  Enter 1-{num_samples}")
        except ValueError:
            print(f"  ⚠️  Invalid input")


# ═══════════════════════════════════════════════════════════════════════════
# MAIN DATA COLLECTION LOOP
# ═══════════════════════════════════════════════════════════════════════════
def main():
    parser = argparse.ArgumentParser(
        description="SONAR v2 Training Data Collector"
    )
    parser.add_argument("--port", default="/dev/ttyUSB0",
                        help="Serial port (e.g., /dev/ttyUSB0, COM3)")
    parser.add_argument("--baud", type=int, default=115200,
                        help="Baud rate")
    parser.add_argument("--output_dir", default="./training_data",
                        help="Output directory for samples")
    parser.add_argument("--duration", type=int, default=5,
                        help="Duration per sample (seconds)")
    parser.add_argument("--samples_per_class", type=int, default=300,
                        help="Target samples per class (for tracking)")
    
    args = parser.parse_args()
    
    # Create output directories
    output_dir = Path(args.output_dir)
    output_dir.mkdir(exist_ok=True)
    
    for class_name in CLASS_NAMES:
        (output_dir / class_name).mkdir(exist_ok=True)
    
    print("╔═══════════════════════════════════════════════════════════╗")
    print("║  SONAR-Integrity v2 | Training Data Collector            ║")
    print("╚═══════════════════════════════════════════════════════════╝\n")
    
    print(f"Target: {args.samples_per_class} samples per class")
    print(f"Duration: {args.duration} seconds per sample")
    print(f"Output: {output_dir}/\n")
    
    # Count existing samples
    sample_counts = {}
    for class_name in CLASS_NAMES:
        class_dir = output_dir / class_name
        sample_counts[class_name] = len(list(class_dir.glob("*.wav")))
    
    print("Existing samples:")
    for class_name in CLASS_NAMES:
        count = sample_counts[class_name]
        progress = count / args.samples_per_class * 100
        bar = f"[{'='*int(progress/5):<20}]"
        print(f"  {class_name:12} {count:3d} / {args.samples_per_class}  {bar} {progress:.0f}%")
    
    # Connect
    print(f"\nConnecting to {args.port}...")
    ser = connect_device(args.port, args.baud)
    
    # Data collection loop
    print("\n" + "="*50)
    print("READY TO COLLECT DATA")
    print("="*50)
    print("\nInstructions:")
    print("  1. When ready, press ENTER to start recording")
    print("  2. Perform one of these actions:")
    print("     - NORMAL: quiet background or normal sounds")
    print("     - PRYING: scrape/tap asset with tool")
    print("     - SOS_KNOCK: knock loudly on device 3× rapidly")
    print("  3. After recording, label the sample")
    print("  4. Repeat until target samples reached")
    print("\nPress Ctrl+C to exit\n")
    
    num_samples_recorded = sum(sample_counts.values())
    
    try:
        while num_samples_recorded < args.samples_per_class * len(CLASS_NAMES):
            # Wait for user
            input("Press ENTER to start recording: ")
            
            # Collect audio
            num_samples = args.duration * SAMPLE_RATE
            audio_data = read_audio_chunk(ser, num_samples=num_samples)
            
            if audio_data is None:
                print("  Skipping...\n")
                continue
            
            # Get label
            class_label = get_class_label()
            
            # Save file
            timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
            filename = output_dir / class_label / f"{timestamp}.wav"
            save_wav(audio_data, str(filename))
            
            # Update count
            sample_counts[class_label] += 1
            
            # Show progress
            print("\nProgress:")
            for cn in CLASS_NAMES:
                count = sample_counts[cn]
                prog = min(100, count / args.samples_per_class * 100)
                bar = f"[{'='*int(prog/5):<20}]"
                print(f"  {cn:12} {count:3d} / {args.samples_per_class}  {bar} {prog:.0f}%")
            
            num_samples_recorded = sum(sample_counts.values())
    
    except KeyboardInterrupt:
        print("\n\nCollection stopped by user")
    
    finally:
        ser.close()
        print(f"\n✓ Collected {num_samples_recorded} total samples")
        print(f"✓ Saved to {output_dir}/")
        print(f"\nNext step: python3 training_pipeline.py --data_dir {output_dir}")


if __name__ == "__main__":
    main()
