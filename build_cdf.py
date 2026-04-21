# -*- coding: utf-8 -*-
"""
从 files/PSM_result.txt 读取 (password \t prob) 的原始概率，构建：
  - probs_raw_desc : 原始概率按降序排列
  - prefix_raw     : 对应的原始概率前缀和
  - sum_raw        : 原始概率总和 S
用于评分时快速计算：score = (sum_{p_i > p} p_i) / (S + p) * 100
"""
import json, pathlib, sys, time

ROOT = pathlib.Path(__file__).resolve().parent
PSM  = ROOT / "files" / "PSM_result.txt"
OUT  = ROOT / "cdf.json"

def load_raw_probs(psm_path: pathlib.Path):
    if not psm_path.exists():
        print(f"[-] 找不到概率文件：{psm_path}")
        sys.exit(1)
    probs = []
    with open(psm_path, "r", encoding="utf-8", errors="ignore") as f:
        for line in f:
            line = line.strip()
            if not line: 
                continue
            # 两列：password \t prob；或一列：prob
            if "\t" in line:
                _, p = line.rsplit("\t", 1)
            else:
                p = line
            try:
                v = float(p)
            except:
                continue
            if v > 0:
                probs.append(v)
    if not probs:
        print("[-] 没解析到有效概率，请检查 PSM_result.txt 格式")
        sys.exit(1)
    return probs

def build_prefix_desc(raw_probs):
    # 原始概率降序 + 前缀和
    raw_probs.sort(reverse=True)
    prefix = []
    s = 0.0
    for v in raw_probs:
        s += v
        prefix.append(s)
    return raw_probs, prefix, s

def main():
    print(f"[+] 读取原始概率：{PSM}")
    raw = load_raw_probs(PSM)
    probs_desc, prefix_raw, sum_raw = build_prefix_desc(raw)
    out = {
        "probs_raw_desc": probs_desc,  # 原始概率（降序）
        "prefix_raw": prefix_raw,      # 原始概率前缀和
        "sum_raw": float(sum_raw),     # 原始总和 S
        "meta": {
            "count": len(probs_desc),
            "created_at": time.strftime("%Y-%m-%d %H:%M:%S"),
            "source": str(PSM)
        }
    }
    with open(OUT, "w", encoding="utf-8") as f:
        json.dump(out, f, ensure_ascii=False, indent=4)
    print(f"[+] 已输出 {OUT}  （条目: {len(probs_desc)}，S≈{sum_raw:.6e}）")

if __name__ == "__main__":
    main()
