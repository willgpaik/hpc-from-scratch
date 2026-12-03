# Does this GPU support BF16 in hardware, or only through emulation?
import torch

print(torch.cuda.get_device_name(0), "| PyTorch", torch.__version__)
print("is_bf16_supported():", torch.cuda.is_bf16_supported())
try:
    print("hardware only:      ", torch.cuda.is_bf16_supported(including_emulation=False))
except TypeError:
    # Older PyTorch (for example 2.2.1) has no including_emulation argument
    # and only checks the hardware in the call above.
    print("hardware only:       n/a in this PyTorch version")
