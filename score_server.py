# -*- coding: utf-8 -*-
import subprocess
import threading
import re
import time
import pathlib
import json
import os
from fastapi import FastAPI, Query, Form
from fastapi.responses import HTMLResponse, JSONResponse
import sqlite3

# --- FastAPI app 和 锁 ---
app = FastAPI()
lock = threading.Lock() # 用于 C++ 进程访问
proc = None # C++ 进程句柄

# --- 文件路径 ---
ROOT = pathlib.Path(__file__).resolve().parent
EXE  = str(ROOT / "fuzzypcfg.exe")
BASE = str(ROOT / "files" / "base_dic.txt")
CDF  = ROOT / "cdf.json"
DATABASE_FILE = ROOT / "users.db"
BLACK_LIST_FILE = ROOT / "files" / "black_list.txt"
ARGON2_EXE = ROOT / "SM_Argon2" / "argon2.exe"

# --- 读取 cdf.json (如果失败会崩溃) ---
with open(CDF, "r", encoding="utf-8") as f:
    _cdf = json.load(f)
PROBS_DESC  = _cdf.get("probs_raw_desc", [])
PREFIX_RAW  = _cdf.get("prefix_raw", [])
SUM_RAW     = float(_cdf.get("sum_raw", 0.0))
if PROBS_DESC and PREFIX_RAW and SUM_RAW > 0:
    print(f"[+] cdf.json loaded: N={len(PROBS_DESC)}  S≈{SUM_RAW:.6e}")
else:
    # 如果内容不完整，启动时会提示，但不会崩溃
    print("!!! cdf.json 内容不完整或 S=0")

# --- 加载黑名单 (如果失败会崩溃) ---
BLACK_LIST = set()
with open(BLACK_LIST_FILE, "r", encoding="utf-8") as f:
    for line in f:
        line = line.strip()
        if line:
            BLACK_LIST.add(line)
print(f"[+] Blacklist loaded: {len(BLACK_LIST)} entries")


# --- 数据库初始化函数 ---
def init_db():
    """
    初始化数据库。请注意，此版本使用新表结构。
    如果数据库操作失败，服务器将无法启动。
    """
    with sqlite3.connect(DATABASE_FILE) as conn:
        cursor = conn.cursor()
        cursor.execute("""
            CREATE TABLE IF NOT EXISTS users (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                username TEXT UNIQUE NOT NULL,
                password_digest TEXT NOT NULL,
                salt TEXT NOT NULL
            )
        """)
        cursor.execute("CREATE INDEX IF NOT EXISTS idx_username ON users (username)")
        conn.commit()
        print(f"[DB] Database '{DATABASE_FILE.name}' initialized with new schema.")

# --- 哈希辅助函数 ---
def hash_password_with_params(password: str, salt: str, m_cost_exponent: int, t_cost_val: int) -> str:
    """使用给定的盐值和 m/t 参数来哈希密码。如果 argon2.exe 失败会崩溃。"""
    t_cost = str(int(t_cost_val))
    m_cost = str(int(m_cost_exponent))
    
    cmd = [str(ARGON2_EXE), salt, "-t", t_cost, "-m", m_cost, "-p", "4", "-l", "24", "-e"]

    result = subprocess.run(
        cmd, input=password, capture_output=True, text=True,
        encoding='utf-8', errors='ignore', timeout=20, check=True # check=True 会在失败时抛出异常
    )
    
    encoded_hash = result.stdout.strip()
    if not (encoded_hash and encoded_hash.lower().startswith("$argon2")):
        raise ValueError("Failed to parse hash from process output.")
    return encoded_hash

def parse_argon2_hash(encoded_hash: str) -> tuple[str, str]:
    """从完整的Argon2哈希字符串中解析出 salt 和 digest"""
    parts = encoded_hash.split('$')
    if len(parts) != 6:
        raise ValueError("Invalid Argon2 hash format")
    return parts[4], parts[5] # salt_b64, digest_b64

def get_new_password_hash(password: str, m_cost_exponent: int, t_cost_val: int) -> tuple[str, str]:
    """为新密码生成盐值和哈希摘要"""
    salt_hex = os.urandom(16).hex()
    full_encoded_hash = hash_password_with_params(password, salt_hex, m_cost_exponent, t_cost_val)
    _, password_digest_b64 = parse_argon2_hash(full_encoded_hash)
    return salt_hex, password_digest_b64

# --- C++ 进程相关函数 ---
pat = re.compile(r'Probability[:=]\s*([0-9eE+\-\.]+)')

def start_proc():
    global proc
    if proc and proc.poll() is None: proc.kill()
    model_dir_to_load = "models_original"
    proc = subprocess.Popen(
        [EXE, "score", BASE, model_dir_to_load],
        stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
        text=True, bufsize=1, cwd=str(ROOT), encoding='utf-8', errors='ignore'
    )
    ready = False
    start_timeout = 10.0
    t_start = time.time()
    while time.time() - t_start < start_timeout:
        line = proc.stdout.readline()
        if not line:
            if proc.poll() is not None: break
            time.sleep(0.05); continue
        if ("Enter a password" in line) or ("Ready" in line) or ("Model loaded successfully" in line):
            ready = True; break
    if ready:
        print("[C++] Score process is ready.")
    else:
        if proc and proc.poll() is None: proc.kill()
        proc = None
        raise RuntimeError(f"C++ score process did not become ready.")

def prob_from_model(pwd: str, timeout: float = 6.0, log: bool = False):
    global proc
    with lock:
        if proc is None or proc.poll() is not None:
            start_proc()

        command = "SCORE_AND_LOG" if log else "SCORE_ONLY"
        proc.stdin.write(f"{command} {pwd}\n")
        proc.stdin.flush()

        t_read_start = time.time()
        probability = None
        output_buffer = []
        prompt_seen = False
        while time.time() - t_read_start < timeout:
            line = proc.stdout.readline()
            if not line:
                if proc.poll() is not None:
                    proc = None
                    return None # 进程意外退出
                time.sleep(0.01)
                continue
            
            output_buffer.append(line.strip())
            m = pat.search(line)
            if m:
                probability = float(m.group(1))

            if "Enter another password:" in line:
                prompt_seen = True
                if probability is not None:
                    return probability # 成功获取
                else:
                    break # C++出错了，但没给概率
        
        # 超时或未找到概率
        if proc and proc.poll() is None:
            proc.kill()
        proc = None
        return None

# --- Honeywords 和评分函数 (保持不变) ---
def generate_honeywords(password: str, count: int = 3) -> list[str]:
    honeywords = set()
    common_suffixes = ["1", "123", "!", "@", "0", "666"]
    for suffix in common_suffixes:
        honeywords.add(password + suffix)
        if len(honeywords) >= count: break
    if password and password[0].isalpha() and len(honeywords) < count:
        first_char = password[0]; rest = password[1:]
        honeywords.add(first_char.upper() + rest if first_char.islower() else first_char.lower() + rest)
    substitutions = {'a': '@', 'e': '3', 'i': '1', 'o': '0', 's': '$', 't': '7'}
    if len(honeywords) < count:
        new_pwd_list = list(password); changed = False
        for i, char in enumerate(new_pwd_list):
            if char.lower() in substitutions:
                new_pwd_list[i] = substitutions[char.lower()]; changed = True; break
        if changed: honeywords.add("".join(new_pwd_list))
    if len(honeywords) < count and password: honeywords.add("!" + password)
    if len(honeywords) < count and password: honeywords.add("#" + password)
    return list(honeywords)[:count]

def score_by_insert_normalize(p: float) -> int:
    if not PROBS_DESC or not PREFIX_RAW or SUM_RAW <= 0 or p is None or p < 0: return 0
    lo, hi, ans = 0, len(PROBS_DESC) - 1, -1
    while lo <= hi:
        mid = (lo + hi) // 2
        if PROBS_DESC[mid] > p: ans = mid; lo = mid + 1
        else: hi = mid - 1
    numerator = PREFIX_RAW[ans] if ans >= 0 else 0.0
    denom = SUM_RAW + p
    if denom <= 0: return 0
    s = numerator / denom * 100.0
    return max(0, min(100, int(round(s))))

def level_of(score: int) -> str:
    return "强" if score >= 50 else "中" if score >= 30 else "弱"

# --- API 路由 ---
@app.get("/", response_class=HTMLResponse)
def index():
    idx = ROOT / "index.html"
    return idx.read_text(encoding="utf-8") if idx.exists() else "<h3>服务已启动</h3>"

@app.get("/api/score")
def api_score(pwd: str = Query(..., max_length=256)):
    default_weak_params = {"score": 0, "level": "弱", "m": 21, "t": 1}
    if len(pwd) < 6: return {**default_weak_params, "error": "password_too_short"}
    if pwd in BLACK_LIST: return {**default_weak_params, "error": "password_in_blacklist"}
    
    real_prob = prob_from_model(pwd, log=False)
    if real_prob is None:
        return JSONResponse({"error":"Failed to get probability"}, status_code=500)

    score = score_by_insert_normalize(real_prob)
    m, t = (10, 1) if score > 33 else (21, 1)

    # 【重要修正】将 probability 和 probability_str 添加回返回的 JSON 中
    return {
        "probability": real_prob,
        "probability_str": f"{real_prob:.6e}",
        "score": score, 
        "level": level_of(score), 
        "m": m, 
        "t": t, 
        "error": None
    }

@app.post("/api/log_components")
async def log_components_endpoint(password: str = Form(...)):
    if password and len(password) >= 6 and password not in BLACK_LIST:
        passwords_to_process = [password] + generate_honeywords(password)
        for pwd_to_log in passwords_to_process:
            prob_from_model(pwd_to_log, timeout=3.0, log=True)
    return {"success": True}

@app.post("/api/register")
async def register_user(username: str = Form(...), password: str = Form(...)):
    if not username or not password or len(password) < 6 or password in BLACK_LIST:
        return JSONResponse({"success": False, "message": "无效的用户名或密码"}, status_code=400)

    real_prob = prob_from_model(password, log=False)
    if real_prob is None:
        return JSONResponse({"success": False, "message": "无法评估密码"}, status_code=500)

    score = score_by_insert_normalize(real_prob)
    m_cost, t_cost = (10, 1) if score > 33 else (21, 1)
    
    salt, digest = get_new_password_hash(password, m_cost, t_cost)

    try:
        with sqlite3.connect(DATABASE_FILE, timeout=10) as conn:
             cursor = conn.cursor()
             cursor.execute("INSERT INTO users (username, salt, password_digest) VALUES (?, ?, ?)", 
                            (username, salt, digest))
             conn.commit()
        return {"success": True, "message": "注册成功"}
    except sqlite3.IntegrityError:
        return JSONResponse({"success": False, "message": "用户名已存在"}, status_code=400)

@app.post("/api/login")
async def login_user(username: str = Form(...), password: str = Form(...)):
    if not username or not password:
        return JSONResponse({"success": False, "message": "用户名或密码不能为空"}, status_code=400)

    with sqlite3.connect(DATABASE_FILE, timeout=10) as conn:
        conn.row_factory = sqlite3.Row
        user_data = conn.execute("SELECT salt, password_digest FROM users WHERE username = ?", (username,)).fetchone()

    if not user_data:
        return JSONResponse({"success": False, "message": "用户名或密码错误"}, status_code=401)

    real_prob = prob_from_model(password, log=False)
    if real_prob is None:
        return JSONResponse({"success": False, "message": "用户名或密码错误"}, status_code=401)
        
    score = score_by_insert_normalize(real_prob)
    m_cost, t_cost = (10, 1) if score > 33 else (21, 1)
    
    _, current_digest = parse_argon2_hash(
        hash_password_with_params(password, user_data['salt'], m_cost, t_cost)
    )
    
    if current_digest == user_data['password_digest']:
        return {"success": True, "message": "登录成功"}
    else:
        return JSONResponse({"success": False, "message": "用户名或密码错误"}, status_code=401)

# --- 服务器启动/关闭事件 ---
@app.on_event("startup")
async def startup_event():
    init_db() 
    start_proc()

@app.on_event("shutdown")
async def shutdown_event():
    global proc
    if proc and proc.poll() is None:
        proc.kill()
        proc = None

