// Portions adapted from BeatDrop-Music-Visualizer, Copyright (c) 2018 Maxim Volskiy and individual contributors.
// Licensed under the BSD 3-Clause License; see Visualizer/LICENSE.txt.
#pragma once
#include <d3d9.h>
#include <memory>
#include <string>
struct HdrSettings {
    float paperWhite = 0; // nits; 0 follows Windows
    float peak = 0;       // nits; 0 follows the display
    float highlights = 1;
    float compression = 1;
    float titleBrightness = 1.5f; // linear RGB multiplier
    float lyricsBrightness = 1.5f;
};
// Optional DXGI presenter. No modern graphics DLL is imported at process startup.
class HdrPresenter {
public:
    HdrPresenter();
    ~HdrPresenter();
    void Reset();
    bool Prepare(IDirect3DDevice9* source, HWND window, std::wstring& reason);
    bool BeginFrame(IDirect3DDevice9* source);
    bool EndFrame(IDirect3DDevice9* source);
    // True when presented or skipped because the GPU is still writing the frame.
    // False requests SDR fallback and supplies an error message.
    // opacity applies a perceptual fade (encoded space) to the presented image; the Desktop
    // Mode window is a layered child, and Windows does not apply that window alpha to this
    // flip-model swap chain. Encoded-space fading keeps HDR as dim as the SDR window at the
    // same opacity instead of letting HDR highlights stay visibly brighter.
    bool Present(IDirect3DDevice9* source, float opacity, std::wstring& reason);
    bool Active() const;
    void ResizeChildToParent();
    bool BeginLegacyComposite(IDirect3DDevice9* source);
    bool EndLegacyComposite(IDirect3DDevice9* source, bool expandHighlights = true);
    bool ExpandPresetHighlights(IDirect3DDevice9* source); // inside scene, before overlays
    bool CaptureSdrExport(IDirect3DDevice9* source); // inside the scene, after overlays
    bool GetSdrExport(IDirect3DSurface9** surface) const; // caller releases
    // True when the preset renders below the display resolution, so the screen texts have to
    // be composed on the display-sized surface instead of being upscaled with the frame.
    bool NeedsFullResOverlay() const;
    // Snapshots the finished preset frame (before any text is drawn) for the overlay pass.
    void CaptureFullResOverlay(IDirect3DDevice9* source); // inside the scene, before the texts
    bool BeginFullResOverlay(IDirect3DDevice9* source); // inside the scene, before the screen texts
    void EndFullResOverlay(IDirect3DDevice9* source);
    HdrSettings settings;
    // Display text only; refuses feedback/title burn-in render targets.
    bool BindTextShader(IDirect3DDevice9* source, bool brighten = true,
        bool lyrics = true);
private:
    struct Impl;
    std::unique_ptr<Impl> p;
};

// Draw-based format conversion; valid between scene boundaries.
bool CopyHdrTexture9(IDirect3DDevice9* device, IDirect3DTexture9* texture,
    IDirect3DSurface9* destination, IDirect3DPixelShader9* copyShader = nullptr,
    bool sceneOpen = false);
