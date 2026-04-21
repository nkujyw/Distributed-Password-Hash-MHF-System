"""
工作流程:
1.  加载主模型文件 (model_*.txt)
2.  加载日志文件 (new_components.log)
3.  将日志中的新组件和计数合并到内存中的模型
4.  将合并后的新模型覆盖写回主模型文件 (model_*.txt)
5.  使用新模型，重新计算 PSM_result.txt 中所有口令的概率
6.  调用 build_cdf.py 重新生成 cdf.json
7.  删除日志文件
"""
import subprocess
import pathlib
import re
import time
import sys
import build_cdf  # 导入 build_cdf.py 脚本

# --- 1. 定义所有文件路径 ---
ROOT = pathlib.Path(__file__).resolve().parent
FILES_DIR = ROOT / "files"
MODEL_DIR= ROOT/"models_original"
# C++ 程序路径
EXE_PATH = ROOT / "fuzzypcfg.exe"
BASE_DIC = FILES_DIR / "base_dic.txt"

# 模型文件
STATS_FILE = MODEL_DIR / "model_stats.txt"
LETTER_FILE = MODEL_DIR / "model_letter.txt"
DIGIT_FILE = MODEL_DIR / "model_digit.txt"
SPECIAL_FILE = MODEL_DIR / "model_special.txt"
CHARACTER_FILE = MODEL_DIR / "model_character.txt"

# 概率和日志文件
PSM_RESULT = FILES_DIR / "PSM_result.txt"
LOG_FILE = ROOT / "new_components.log"

# 将日志中的组件类型映射到其模型文件和统计键 (L, D, S, C)
COMP_MAP = {
    "Letter": (LETTER_FILE, "L"),
    "Digit": (DIGIT_FILE, "D"),
    "Special": (SPECIAL_FILE, "S"),
    "Character": (CHARACTER_FILE, "C"),
}

# --- 2. 辅助函数 ---

def load_stats(path):
    """加载 model_stats.txt 文件"""
    stats = {}
    print(f"  -> Reading stats from {path.name}")
    try:
        with open(path, 'r', encoding='utf-8') as f:
            for line in f:
                line = line.strip()
                if not line:
                    continue
                try:
                    key, val = line.split()
                    stats[key] = float(val) # L, D, S, C 和 pcon 等都是 double/float
                except ValueError:
                    print(f"     Warning: Skipping malformed line in stats: {line}")
    except FileNotFoundError:
        print(f"!!! Error: {path.name} not found. Cannot proceed.")
        sys.exit(1)
    return stats

def load_components(path):
    """加载 model_letter.txt 等组件文件"""
    components = {}
    print(f"  -> Reading components from {path.name}")
    try:
        with open(path, 'r', encoding='utf-8') as f:
            for line in f:
                line = line.strip()
                if not line:
                    continue
                try:
                    comp_str, freq_str = line.split('\t', 1)
                    components[comp_str] = int(freq_str)
                except ValueError:
                    print(f"     Warning: Skipping malformed line in components: {line}")
    except FileNotFoundError:
        print(f"     Info: {path.name} not found, will create a new one.")
        pass # 文件可以不存在，我们会创建它
    return components

def save_stats(path, stats_data):
    """保存更新后的 model_stats.txt"""
    print(f"  -> Writing new stats to {path.name}")
    with open(path, 'w', encoding='utf-8') as f:
        for key, val in stats_data.items():
            if key in ["L", "D", "S", "C"]:
                # 保存为整数总数
                f.write(f"{key} {int(val)}\n")
            else:
                # 保存概率
                f.write(f"{key} {val}\n")

def save_components(path, comp_data):
    """保存更新后的组件文件"""
    print(f"  -> Writing new components to {path.name}")
    with open(path, 'w', encoding='utf-8') as f:
        # 排序以保证文件一致性
        for comp_str, freq in sorted(comp_data.items()):
            f.write(f"{comp_str}\t{freq}\n")

def run_psm_recalculation():
    # 注意：在Python 3.10+的Windows上，这里需要显式使用 'cls'
    # 但为了兼容性，我们不添加清屏命令
    print(f"\n[5/7] Starting C++ 'rescore' process for {PSM_RESULT.name}...")
    
    psm_in_path = PSM_RESULT
    psm_out_path = PSM_RESULT.with_suffix(".txt.tmp") # 临时输出文件

    # 1. 准备 C++ 'rescore' 命令
    # 【重要修复】添加第6个参数: 模型目录
    rescore_cmd = [
        str(EXE_PATH),
        "rescore",
        str(BASE_DIC),
        str(psm_in_path),
        str(psm_out_path),
        str(MODEL_DIR)  # <-- 添加了这个缺失的参数
    ]
    
    print(f"  -> Executing: {' '.join(rescore_cmd)}")
    print(f"  -> C++ is now re-scoring {psm_in_path.name} to {psm_out_path.name}.")

    try:
        # 移除 shell=True，直接执行列表命令更安全
        # 并且不捕获 stdout/stderr，让它们直接显示在控制台，方便调试
        result = subprocess.run(
            rescore_cmd, 
            cwd=str(ROOT), 
            check=True,
            text=True,
            encoding='utf-8',
            errors='ignore'
        )
        
        print("  --- C++ Process End ---")

    except subprocess.CalledProcessError as e:
        print("!!! C++ 'rescore' process failed!")
        print(f"  Return Code: {e.returncode}")
        # e.stdout 和 e.stderr 在 check=True 模式下默认不被捕获，
        # C++程序的输出会直接显示在终端上，这正是我们需要的。
        print("!!! Aborting batch update.")
        sys.exit(1)
    except FileNotFoundError:
        print(f"!!! Error: Command '{rescore_cmd[0]}' not found. Make sure fuzzypcfg.exe is in the correct path.")
        sys.exit(1)

    print("  -> C++ re-scoring finished.")

    # 3. 用新文件覆盖旧文件
    try:
        if psm_in_path.exists():
            psm_in_path.unlink() # 删除旧文件
        psm_out_path.rename(psm_in_path) # 将 .tmp 重命名为主文件
        print(f"  -> {PSM_RESULT.name} has been updated.")
    except Exception as e:
        print(f"!!! Error updating {PSM_RESULT.name}: {e}")
        sys.exit(1)

# --- 3. 主执行函数 ---

def main():
    print("=== Starting Nightly Batch Update ===")
    
    # --- 步骤 1: 加载主模型 ---
    print("\n[1/7] Loading existing models...")
    try:
        stats = load_stats(STATS_FILE)
        
        # 将所有组件模型加载到内存
        models = {}
        for comp_type, (path, stats_key) in COMP_MAP.items():
            models[comp_type] = load_components(path)
            
    except Exception as e:
        print(f"!!! Fatal Error during loading: {e}")
        sys.exit(1)
        
    # --- 步骤 2: 加载日志文件 ---
    print(f"\n[2/7] Loading log file: {LOG_FILE.name}...")
    if not LOG_FILE.exists():
        print("  -> Log file not found. No model updates to merge.")
        
        # 即使没有模型更新，我们也应该重新计算 PSM 和 cdf
        # 因为模型文件可能在别处被手动更改了
        print("\n[3/7] Skipping model merging (no log file).")
        print("\n[4/7] Skipping model saving (no changes).")

        run_psm_recalculation()

        print("\n[6/7] Re-building cdf.json...")
        build_cdf.main()
        print("\n[7/7] Skipping log file cleanup (no log file).")
        
        print("\n=== Batch Update Complete (No new components) ===")
        return

    # --- 步骤 3: 合并模型 ---
    print("\n[3/7] Merging new components into models...")
    new_comp_count = 0
    new_rule_counts = {}
    
    with open(LOG_FILE, 'r', encoding='utf-8') as f:
        for line in f:
            line = line.strip()
            if not line: continue
            
            try:
                parts = line.split('\t')
                log_type = parts[0]
                
                if log_type == "COMP" and len(parts) == 3: # COMP \t Letter \t password
                    _, comp_type, comp_str = parts
                    if comp_type in models:
                        # 1. 更新组件字典
                        models[comp_type][comp_str] = models[comp_type].get(comp_str, 0) + 1
                        # 2. 更新总数 (L, D, S, C)
                        stats_key = COMP_MAP[comp_type][1]
                        stats[stats_key] += 1.0
                        new_comp_count += 1
                        
                elif log_type == "RULE" and len(parts) == 3: # RULE \t con \t 2
                    _, rule_name, rule_count = parts
                    new_rule_counts[rule_name] = new_rule_counts.get(rule_name, 0) + int(rule_count)
                    
            except Exception as e:
                print(f"     Warning: Skipping malformed log line: {line} ({e})")

    print(f"  -> Merged {new_comp_count} new component entries.")
    
    if new_rule_counts:
        print("  -> Logged new rule counts (Note: pcon/pleet etc. probabilities are *not* updated):")
        for rule, count in new_rule_counts.items():
            print(f"     - {rule}: {count} new occurrences")
            
    # --- 步骤 4: 保存新模型 ---
    print("\n[4/7] Saving updated models to disk...")
    try:
        # 保存 L, D, S, C 等
        save_stats(STATS_FILE, stats)
        
        # 保存 model_letter.txt 等
        for comp_type, model_data in models.items():
            path = COMP_MAP[comp_type][0]
            save_components(path, model_data)
    except Exception as e:
        print(f"!!! Fatal Error during saving: {e}")
        sys.exit(1)

    # --- 步骤 5: 重新计算 PSM ---
    # (这一步现在会使用我们刚保存的新模型)
    run_psm_recalculation()

    # --- 步骤 6: 重新构建 cdf.json ---
    print("\n[6/7] Re-building cdf.json...")
    try:
        build_cdf.main() # 调用 build_cdf.py 的 main 函数
        print("  -> cdf.json has been updated.")
    except Exception as e:
        print(f"!!! Fatal Error during cdf build: {e}")
        sys.exit(1)

    # --- 步骤 7: 清理日志文件 ---
    print(f"\n[7/7] Cleaning up {LOG_FILE.name}...")
    try:
        LOG_FILE.unlink() # 删除日志文件
        print("  -> Log file removed.")
    except Exception as e:
        print(f"!!! Error cleaning up log file: {e}")

    print("\n=== Batch Update Complete! ===")

if __name__ == "__main__":
    
    if not EXE_PATH.exists():
        print(f"!!! Error: {EXE_PATH.name} not found.")
        print("Please compile the C++ code first.")
        sys.exit(1)
        
    if not PSM_RESULT.exists():
        print(f"!!! Error: {PSM_RESULT.name} not found.")
        print("This file is required to re-calculate probabilities.")
        sys.exit(1)
        
    if not BASE_DIC.exists():
        print(f"!!! Error: {BASE_DIC.name} not found.")
        print("This file is required by the C++ score process.")
        sys.exit(1)

    start_time = time.time()
    main()
    end_time = time.time()
    print(f"Total time taken: {end_time - start_time:.2f} seconds.")
