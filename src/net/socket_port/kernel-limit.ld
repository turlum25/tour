/* SPDX-License-Identifier: MIT */
ASSERT(__kernel_end <= 0x003ff000, "TOUR kernel exceeds low 4 MiB mapping; refusing unsafe build")
