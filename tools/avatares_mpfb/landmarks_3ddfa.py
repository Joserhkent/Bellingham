#!/usr/bin/env python3
"""Paso 2 — Landmarks faciales 3D desde una foto con 3DDFA_V2 (CPU).

Se ejecuta FUERA de Blender, en el entorno virtual de 3DDFA_V2:

    git clone https://github.com/cleardusk/3DDFA_V2 ~/refs/3DDFA_V2      # MIT
    cd ~/refs/3DDFA_V2 && python3 -m venv .venv && . .venv/bin/activate
    pip install torch torchvision opencv-python-headless pyyaml cython scipy scikit-image matplotlib
    sh build.sh   # en FaceBoxes/utils/nms/cpu_nms.pyx cambiar np.int_t -> np.intp_t y np.int -> np.intp (numpy 2)
    python tools/avatares_mpfb/landmarks_3ddfa.py --repo ~/refs/3DDFA_V2 \
        --foto data/avatares/joserh/joserh_frente.jpg --vista frente \
        --salida data/avatares/joserh/landmarks_frente.json

Salida JSON: 68 landmarks (convención iBUG-68) con x, y en píxeles de la foto y z relativa
(misma escala que x, y; z crece hacia la cámara). Es lo que consumen ajustar_rostro.py y
proyectar_fotos.py.

PRIVACIDAD: no ejecutar sobre fotos de un integrante sin su consentimiento firmado
(docs/avatares/GUIA_DIGITALIZACION_AVATARES.md §1). Las fotos y los JSON van en data/avatares/
(ignorada por git).
"""
import argparse
import json
import os
import sys


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--repo", required=True, help="carpeta clonada de 3DDFA_V2")
    ap.add_argument("--foto", required=True)
    ap.add_argument("--vista", choices=["frente", "izq", "der"], required=True)
    ap.add_argument("--salida", required=True)
    ap.add_argument("--config", default="configs/mb1_120x120.yml")
    ap.add_argument("--onnx", action="store_true", help="usar onnxruntime (requiere torch < 2.9 para convertir)")
    args = ap.parse_args()

    foto = os.path.abspath(args.foto)
    salida = os.path.abspath(args.salida)
    repo = os.path.abspath(os.path.expanduser(args.repo))
    sys.path.insert(0, repo)
    os.chdir(repo)  # 3DDFA_V2 resuelve sus pesos y configs con rutas relativas

    import cv2
    import yaml
    cfg = yaml.load(open(args.config), Loader=yaml.SafeLoader)
    if args.onnx:
        from FaceBoxes.FaceBoxes_ONNX import FaceBoxes_ONNX
        from TDDFA_ONNX import TDDFA_ONNX
        tddfa, detector = TDDFA_ONNX(**cfg), FaceBoxes_ONNX()
    else:  # PyTorch en CPU: evita la conversión a ONNX, que falla con torch >= 2.9 (exportador dynamo)
        from FaceBoxes import FaceBoxes
        from TDDFA import TDDFA
        tddfa, detector = TDDFA(gpu_mode=False, **cfg), FaceBoxes()

    img = cv2.imread(foto)
    if img is None:
        sys.exit(f"No se pudo leer {foto}")
    boxes = detector(img)
    if len(boxes) == 0:
        sys.exit("No se detectó ningún rostro (revisar iluminación / encuadre)")
    # Si hay varias caras, la de mayor área es la del integrante
    boxes = sorted(boxes, key=lambda b: (b[2] - b[0]) * (b[3] - b[1]), reverse=True)[:1]
    params, rois = tddfa(img, boxes)
    ver = tddfa.recon_vers(params, rois, dense_flag=False)[0]  # (3, 68)

    h, w = img.shape[:2]
    data = {
        "foto": os.path.relpath(foto, os.path.dirname(salida)),
        "vista": args.vista,
        "ancho": int(w),
        "alto": int(h),
        "convencion": "ibug68",
        "landmarks": [[float(ver[0, i]), float(ver[1, i]), float(ver[2, i])] for i in range(ver.shape[1])],
    }
    os.makedirs(os.path.dirname(salida), exist_ok=True)
    with open(salida, "w") as f:
        json.dump(data, f, indent=1)
    print(f"{ver.shape[1]} landmarks -> {salida}")


if __name__ == "__main__":
    main()
