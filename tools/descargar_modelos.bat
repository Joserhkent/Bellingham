@echo off
cd /d "%~dp0\.."
if not exist models\whisper mkdir models\whisper
for %%m in (ggml-small-q5_1.bin ggml-base-q5_1.bin) do (
    if not exist models\whisper\%%m curl -L --fail -o models\whisper\%%m.part https://huggingface.co/ggerganov/whisper.cpp/resolve/main/%%m && move models\whisper\%%m.part models\whisper\%%m
)
