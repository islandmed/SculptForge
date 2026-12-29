---
fixed: Exporting an MP4 (Windows and Mac): when the system refuses the memory for a frame, the export stops with a message that names the frame, instead of a crash. No half file is left, and an earlier file of that name stays.
---
OsVideoEncoderApple.mm write(): CVPixelBufferLockBaseAddress and the address are checked, the error carries the CVReturn number, the buffer is released on every way out. OsVideoEncoderWin.cpp: the same for Lock, MFCreateSample and MFCreateMediaType (HRESULT). Linux writes to ffmpeg, whose writes were checked already. Not known to be the crash of os_video_encoder_mac on 12-22.
