import pathlib
import numpy as np
import math

ROOT = pathlib.Path(__file__).resolve().parent

EPSILON = 0.25
DELTA = 1e-6 
NOISE_TYPE = 'laplace'

ORIGINAL_MODEL_FOLDER = ROOT / "models_original" 
DP_MODEL_FOLDER = ROOT / "models_dp"             

ORIGINAL_MODEL_FILES = {
    "stats": ORIGINAL_MODEL_FOLDER / "model_stats.txt",
    "Letter": ORIGINAL_MODEL_FOLDER / "model_letter.txt",
    "Digit": ORIGINAL_MODEL_FOLDER / "model_digit.txt",
    "Special": ORIGINAL_MODEL_FOLDER / "model_special.txt",
    "Character": ORIGINAL_MODEL_FOLDER / "model_character.txt",
}
DP_MODEL_FILES = {
    "stats": DP_MODEL_FOLDER / "dp_model_stats.txt", 
    "Letter": DP_MODEL_FOLDER / "dp_model_letter.txt",
    "Digit": DP_MODEL_FOLDER / "dp_model_digit.txt",
    "Special": DP_MODEL_FOLDER / "dp_model_special.txt",
    "Character": DP_MODEL_FOLDER / "dp_model_character.txt",
}
# 组件类型到统计键的映射
STATS_KEYS = {"Letter": "L", "Digit": "D", "Special": "S", "Character": "C"}

# --- 噪声函数 ---
def add_noise(frequency):
    if NOISE_TYPE == 'laplace':
        # 拉普拉斯噪声: b = sensitivity / epsilon
        # 频率计数的敏感度通常为 1
        sensitivity = 1.0
        b = sensitivity / EPSILON
        noise = np.random.laplace(0, b)
    elif NOISE_TYPE == 'gaussian':
        # 高斯噪声: sigma ≈ sqrt(2 * log(1.25 / delta)) * sensitivity / epsilon
        sensitivity = 1.0
        sigma = math.sqrt(2 * math.log(1.25 / DELTA)) * sensitivity / EPSILON
        noise = np.random.normal(0, sigma)
    else:
        raise ValueError("Invalid NOISE_TYPE. Use 'laplace' or 'gaussian'.")

    noisy_freq = frequency + noise
    # 频率不能为负数，截断为0
    return max(0, round(noisy_freq)) # 四舍五入为整数

# --- 主逻辑 ---
print(f"Adding {NOISE_TYPE} noise with epsilon={EPSILON}" + (f", delta={DELTA}" if NOISE_TYPE == 'gaussian' else ""))

new_total_counts = {"L": 0.0, "D": 0.0, "S": 0.0, "C": 0.0}

# 处理组件文件
for comp_type, original_file in ORIGINAL_MODEL_FILES.items():
    if comp_type == "stats":
        continue # stats 文件最后处理

    dp_file = DP_MODEL_FILES[comp_type]
    stats_key = STATS_KEYS.get(comp_type)
    print(f"Processing {original_file.name} -> {dp_file.name}...")

    try:
        with open(original_file, 'r', encoding='utf-8') as f_in, \
             open(dp_file, 'w', encoding='utf-8') as f_out:
            count = 0
            for line in f_in:
                line = line.strip()
                if not line: continue
                try:
                    component, freq_str = line.split('\t', 1)
                    original_freq = int(freq_str)
                    noisy_freq = add_noise(original_freq)

                    f_out.write(f"{component}\t{noisy_freq}\n")
                    if stats_key:
                        new_total_counts[stats_key] += noisy_freq # 累加新的总数
                    count += 1
                except ValueError:
                    print(f"  Warning: Skipping malformed line: {line}")
            print(f"  Processed {count} components.")
    except FileNotFoundError:
        print(f"  Warning: {original_file.name} not found, skipping.")

# 处理并写入新的 stats 文件
print(f"Processing {ORIGINAL_MODEL_FILES['stats'].name} -> {DP_MODEL_FILES['stats'].name}...")
original_stats = {}
try:
    with open(ORIGINAL_MODEL_FILES['stats'], 'r', encoding='utf-8') as f_in:
         for line in f_in:
            line = line.strip()
            if not line: continue
            try:
                key, val_str = line.split()
                original_stats[key] = val_str # 保留原始概率值 pcon 等
            except ValueError:
                 print(f"  Warning: Skipping malformed line in stats: {line}")

except FileNotFoundError:
    print(f"  Error: {ORIGINAL_MODEL_FILES['stats'].name} not found. Cannot create DP stats file.")
    exit(1)

with open(DP_MODEL_FILES['stats'], 'w', encoding='utf-8') as f_out:
    for key, val in original_stats.items():
        if key in new_total_counts:
             # 写入新的总数 L', D', S', C'
             f_out.write(f"{key} {int(new_total_counts[key])}\n")
        else:
             # 保留原始的 pcon, pleet 等概率
             f_out.write(f"{key} {val}\n")
    print(f"  Wrote new total counts: L={int(new_total_counts['L'])}, D={int(new_total_counts['D'])}, S={int(new_total_counts['S'])}, C={int(new_total_counts['C'])}")

print("DP model files created successfully.")