import time
import torch

n = 4096
print(torch.cuda.get_device_name(0))

for dtype in (torch.float32, torch.float64):
    a = torch.randn(n, n, device="cuda", dtype=dtype)
    b = torch.randn(n, n, device="cuda", dtype=dtype)
    for _ in range(3):          # warm-up
        a @ b
    torch.cuda.synchronize()

    iters = 20
    t0 = time.perf_counter()
    for _ in range(iters):
        a @ b
    torch.cuda.synchronize()
    dt = (time.perf_counter() - t0) / iters
    print(f"{str(dtype):15s} {2 * n**3 / dt / 1e9:8.1f} GFLOPS")
