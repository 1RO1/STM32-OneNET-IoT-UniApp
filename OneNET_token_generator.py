import hmac
import hashlib
import base64
import urllib.parse

def make_token(res: str, et: int, key_b64: str, method: str = "md5") -> str:

    version = "2018-10-31" if "/devices/" in res else "2022-05-01"

    key = base64.b64decode(key_b64)
    msg = "%s\n%s\n%s\n%s" % (et, method, res, version)
    h = hmac.new(key, msg.encode("utf-8"), getattr(hashlib, method))
    sign = base64.b64encode(h.digest()).decode("utf-8")

    tok = "version=%s&res=%s&et=%s&method=%s&sign=%s" % (
        version,
        urllib.parse.quote(res, safe=""),
        et,
        method,
        urllib.parse.quote(sign, safe=""),
    )
    return tok

def ask(label: str, default: str = "") -> str:
    s = input(label).strip()
    return s or default

if __name__ == "__main__":
    print("=" * 60)
    print("OneNET token 生成器")
    print("=" * 60)
    print("说明：et 填过期时间戳(秒)。想长期有效可填大值，例如 2050 年：")
    print("     python -c \"import time;print(int(time.time())+3600)\"  看当前+1小时")
    print()

    res = ask("res   (如 products/产品ID/devices/设备名 或 userid/用户ID): ")
    et  = ask("et    (过期时间戳, 秒): ")
    key = ask("key   (设备密钥 或 AccessKey, 一段base64字符串): ")
    method = ask("method (md5/sha1/sha256, 默认md5): ") or "md5"

    if res and et and key:
        token = make_token(res, int(float(et)), key, method)
        print()
        print("-" * 60)
        print("生成成功！把下面整行(含 version= 开头)复制到对应文件：")
        print()
        print(token)
        print()
        print("-" * 60)
    else:
        print("信息不完整，已退出。")
