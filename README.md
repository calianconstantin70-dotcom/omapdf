# OmaPDF — Studio PDF Profesional & AI (C++20 + Qt6 + Poppler + qpdf + OpenCV)

Construit după metoda **DHH / Gavin Nugent (OmaTools)**, inspirat direct din arhitectura **omacom/omawrite** și **omacom/omacut**:
- **Core nativ C++20 + Qt6** (`omapdf_core` + teste automate `Qt6::Test` / `CTest`) — pornire instantanee (~58 ms), fără Electron.
- **Tematizare Live Omarchy (`ThemeLive`)** — citește live `~/.local/state/omarchy/current/theme/colors.toml` și rotunjirea colțurilor Hyprland (`decoration:rounding`).
- **Interfață Bilingvă completă (`RO` implicit + `EN`)** cu comutare instantanee din bara de sus.
- **Vizualizator & Editor PDF complet (`libqpdf` + `poppler-cpp`):**
  - Tab-uri multiple, miniaturi drag-and-drop, cuprins, găsire `Ctrl+F`, zoom, mod noapte;
  - Evidențiere, subliniere, creion, adăugare text, notițe, semnătură (desenată/PNG), decupare (`/CropBox`), unire (`Merge`), împărțire în fișiere (`Split`), extragere, rotire, ștergere și reordonare pagini, comprimare și export 300 DPI.
- **AI Studio (Offline + Cloud):**
  - Ecran Setup AI (cu buton *Omite / Skip*);
  - OCR bilingv (`tesseract -l ron+eng` → text sau PDF căutabil);
  - Radieră AI (`cv::inpaint`) și Clarificare Scan (`bilateralFilter` + `Lanczos` + `CLAHE`);
  - Traducere, Rezumat, Rescriere și Întreabă PDF prin **Ollama local** sau **Google Gemini (`gemini-4-hydrogen` / `neon` / `carbon` / `3.1-pro`)**.

## Compilare (CMake + Ninja) & Teste
```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
ninja -C build
ctest --test-dir build --output-on-failure
```

## Capturi de Ecran (OmaTools / OmaImage Dark Studio UI)

### Ecran Principal (Română — Fără Document Deschis)
![OmaPDF Welcome RO](assets/screenshots/omapdf-welcome-ro.png)

### Studio Activ & Editare PDF (Română)
![OmaPDF Studio RO](assets/screenshots/omapdf-studio-ro.png)

### Comutare Instantanee în Engleză (EN)
![OmaPDF Studio EN](assets/screenshots/omapdf-studio-en.png)
