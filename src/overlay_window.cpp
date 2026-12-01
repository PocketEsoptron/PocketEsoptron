#include <windows.h>
#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include "overlay_window.hpp"
#include <GL/wglew.h>
#include <d3d11.h>
#include <dxgi1_3.h>
#include <dcomp.h>
#include <wrl/client.h>
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#include <iostream>
#include <string>

using Microsoft::WRL::ComPtr;

namespace OverlayWindow {
    static GLFWwindow* shown = nullptr;
    static GLFWwindow* drawing = nullptr;
    static int width = 0, height = 0;
    static GLuint framebuffer = 0, texture = 0;

    // The picture shared with Direct3D and shown by DirectComposition, it never
    // leaves the graphics card.
    struct Shared {
        ComPtr<ID3D11Device> device;
        ComPtr<ID3D11DeviceContext> context;
        ComPtr<ID3D11Texture2D> picture;
        ComPtr<IDXGISwapChain1> chain;
        ComPtr<IDCompositionDevice> composition;
        ComPtr<IDCompositionTarget> target;
        ComPtr<IDCompositionVisual> visual;
        // OpenGL's handles of the device and the picture
        HANDLE deviceHandle = nullptr;
        HANDLE pictureHandle = nullptr;
        bool locked = false;

        bool start(IDXGIAdapter* adapter);
        bool begin();
        bool end();
        void stop();
    };
    static Shared shared;

    // The picture read back and given to Windows whole, for a card that can't
    // share it. Takes a lot more of the CPU.
    struct Copied {
        HDC dc = nullptr;
        HBITMAP bitmap = nullptr;
        HGDIOBJ before = nullptr;
        void* pixels = nullptr;

        bool start();
        void end();
        void stop();
    };
    static Copied copied;

    enum class Way { None, Shared, Copied };
    static Way way = Way::None;
    static bool clickThrough = true;

    static void newTexture() {
        if (texture) glDeleteTextures(1, &texture);
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
    }

    static bool attachTexture() {
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
        return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    }

    bool Shared::start(IDXGIAdapter* adapter) {
        if (FAILED(D3D11CreateDevice(adapter, D3D_DRIVER_TYPE_UNKNOWN, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
            nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, &context))) return false;

        D3D11_TEXTURE2D_DESC description = {};
        description.Width = width;
        description.Height = height;
        description.MipLevels = 1;
        description.ArraySize = 1;
        description.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        description.SampleDesc.Count = 1;
        description.BindFlags = D3D11_BIND_RENDER_TARGET;
        if (FAILED(device->CreateTexture2D(&description, nullptr, &picture))) return false;

        // only works on the card OpenGL draws with
        deviceHandle = wglDXOpenDeviceNV(device.Get());
        if (!deviceHandle) return false;
        newTexture();
        pictureHandle = wglDXRegisterObjectNV(deviceHandle, picture.Get(), texture, GL_TEXTURE_2D, WGL_ACCESS_WRITE_DISCARD_NV);
        if (!pictureHandle) return false;
        if (!wglDXLockObjectsNV(deviceHandle, 1, &pictureHandle)) return false;
        bool complete = attachTexture();
        wglDXUnlockObjectsNV(deviceHandle, 1, &pictureHandle);
        if (!complete) return false;

        ComPtr<IDXGIFactory2> factory;
        if (FAILED(adapter->GetParent(IID_PPV_ARGS(&factory)))) return false;
        DXGI_SWAP_CHAIN_DESC1 chainDescription = {};
        chainDescription.Width = width;
        chainDescription.Height = height;
        chainDescription.Format = description.Format;
        chainDescription.SampleDesc.Count = 1;
        chainDescription.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        chainDescription.BufferCount = 2;
        chainDescription.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
        chainDescription.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
        if (FAILED(factory->CreateSwapChainForComposition(device.Get(), &chainDescription, nullptr, &chain))) return false;

        ComPtr<IDXGIDevice1> dxgi;
        if (FAILED(device.As(&dxgi))) return false;
        // at 1 Present spins until Windows took the last frame
        dxgi->SetMaximumFrameLatency(2);
        if (FAILED(DCompositionCreateDevice(dxgi.Get(), IID_PPV_ARGS(&composition)))) return false;
        if (FAILED(composition->CreateTargetForHwnd(glfwGetWin32Window(shown), TRUE, &target))) return false;
        if (FAILED(composition->CreateVisual(&visual))) return false;
        // GL's rows go from the bottom up
        D2D_MATRIX_3X2_F flip = {};
        flip.m11 = 1;
        flip.m22 = -1;
        flip.dy = (float)height;
        if (FAILED(visual->SetTransform(flip)) || FAILED(visual->SetContent(chain.Get()))) return false;
        return SUCCEEDED(target->SetRoot(visual.Get())) && SUCCEEDED(composition->Commit());
    }

    bool Shared::begin() {
        locked = wglDXLockObjectsNV(deviceHandle, 1, &pictureHandle) != FALSE;
        return locked;
    }

    bool Shared::end() {
        if (!locked) return false;
        locked = false;
        if (!wglDXUnlockObjectsNV(deviceHandle, 1, &pictureHandle)) return false;
        ComPtr<ID3D11Texture2D> back;
        if (FAILED(chain->GetBuffer(0, IID_PPV_ARGS(&back)))) return false;
        context->CopyResource(back.Get(), picture.Get());
        return SUCCEEDED(chain->Present(0, 0));
    }

    void Shared::stop() {
        if (locked) wglDXUnlockObjectsNV(deviceHandle, 1, &pictureHandle);
        if (pictureHandle) wglDXUnregisterObjectNV(deviceHandle, pictureHandle);
        if (deviceHandle) wglDXCloseDeviceNV(deviceHandle);
        *this = Shared();
    }

    bool Copied::start() {
        newTexture();
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_BGRA, GL_UNSIGNED_BYTE, nullptr);
        if (!attachTexture()) return false;
        // a positive height is bottom up, as GL's rows
        BITMAPINFO format = {};
        format.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        format.bmiHeader.biWidth = width;
        format.bmiHeader.biHeight = height;
        format.bmiHeader.biPlanes = 1;
        format.bmiHeader.biBitCount = 32;
        format.bmiHeader.biCompression = BI_RGB;
        dc = CreateCompatibleDC(nullptr);
        bitmap = CreateDIBSection(dc, &format, DIB_RGB_COLORS, &pixels, nullptr, 0);
        if (!dc || !bitmap) return false;
        before = SelectObject(dc, bitmap);

        // the style set anew: UpdateLayeredWindow refuses a window that had
        // SetLayeredWindowAttributes, which GLFW calls for the click-through
        HWND hwnd = glfwGetWin32Window(shown);
        LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        SetWindowLongPtrW(hwnd, GWL_EXSTYLE, exStyle & ~WS_EX_LAYERED);
        SetWindowLongPtrW(hwnd, GWL_EXSTYLE, exStyle | WS_EX_LAYERED);
        return true;
    }

    void Copied::end() {
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, width, height, GL_BGRA, GL_UNSIGNED_BYTE, pixels);
        POINT corner = {};
        SIZE size = { width, height };
        BLENDFUNCTION blend = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
        UpdateLayeredWindow(glfwGetWin32Window(shown), nullptr, nullptr, &size, dc, &corner, 0, &blend, ULW_ALPHA);
    }

    void Copied::stop() {
        if (before) SelectObject(dc, before);
        if (bitmap) DeleteObject(bitmap);
        if (dc) DeleteDC(dc);
        *this = Copied();
    }

    static bool startShared() {
        if (!WGLEW_NV_DX_interop2) return false;
        ComPtr<IDXGIFactory1> factory;
        if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) return false;
        ComPtr<IDXGIAdapter> adapter;
        for (UINT i = 0; SUCCEEDED(factory->EnumAdapters(i, adapter.ReleaseAndGetAddressOf())); i++) {
            if (shared.start(adapter.Get())) {
                way = Way::Shared;
                std::cout << "Overlay window: shared" << std::endl;
                return true;
            }
            shared.stop();
        }
        return false;
    }

    static bool startCopied() {
        if (!copied.start()) {
            copied.stop();
            way = Way::None;
            std::cerr << "Overlay window: no way to show it" << std::endl;
            return false;
        }
        way = Way::Copied;
        std::cout << "Overlay window: copied" << std::endl;
        return true;
    }

    GLFWwindow* Create(int windowWidth, int windowHeight, const char* title) {
        width = windowWidth;
        height = windowHeight;
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
        drawing = glfwCreateWindow(64, 64, title, NULL, NULL);
        if (!drawing) return nullptr;

        // borderless, transparent, always on top, and click-through until the menu opens
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        glfwWindowHint(GLFW_DECORATED, GLFW_FALSE);
        glfwWindowHint(GLFW_TRANSPARENT_FRAMEBUFFER, GLFW_TRUE);
        glfwWindowHint(GLFW_FLOATING, GLFW_TRUE);
        glfwWindowHint(GLFW_MOUSE_PASSTHROUGH, GLFW_TRUE);
        glfwWindowHint(GLFW_FOCUS_ON_SHOW, GLFW_FALSE);
        shown = glfwCreateWindow(width, height, title, NULL, NULL);
        glfwDefaultWindowHints();
        if (!shown) {
            Destroy();
            return nullptr;
        }
        glfwMakeContextCurrent(drawing);
        return shown;
    }

    bool StartDrawing() {
        glGenFramebuffers(1, &framebuffer);
        return startShared() || startCopied();
    }

    // e.g. the graphics driver restarted. Shared again if it can, and with
    // no way to show anything the window lets every click through.
    static void fallBack() {
        shared.stop();
        if (startShared() || startCopied()) return;
        SetClickThrough(true);
    }

    void BeginFrame() {
        if (way == Way::Shared && !shared.begin()) fallBack();
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
        // A layered window lets clicks through where a pixel is fully
        // see-through, so while it takes clicks nothing is quite 0.
        float alpha = way == Way::Copied && !clickThrough ? 1.0f / 255.0f : 0.0f;
        glClearColor(0.0f, 0.0f, 0.0f, alpha);
        glClear(GL_COLOR_BUFFER_BIT);
    }

    void EndFrame() {
        if (way == Way::Shared && !shared.end()) fallBack();
        else if (way == Way::Copied) copied.end();
    }

    void SetClickThrough(bool through) {
        if (way == Way::None) through = true;
        clickThrough = through;
        if (way != Way::Copied) {
            glfwSetWindowAttrib(shown, GLFW_MOUSE_PASSTHROUGH, through ? GLFW_TRUE : GLFW_FALSE);
            return;
        }
        HWND hwnd = glfwGetWin32Window(shown);
        LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        SetWindowLongPtrW(hwnd, GWL_EXSTYLE, through ? exStyle | WS_EX_TRANSPARENT : exStyle & ~WS_EX_TRANSPARENT);
    }

    void Destroy() {
        shared.stop();
        copied.stop();
        way = Way::None;
        if (drawing) {
            glDeleteTextures(1, &texture);
            glDeleteFramebuffers(1, &framebuffer);
        }
        texture = framebuffer = 0;
        if (shown) glfwDestroyWindow(shown);
        if (drawing) glfwDestroyWindow(drawing);
        shown = drawing = nullptr;
    }
}
