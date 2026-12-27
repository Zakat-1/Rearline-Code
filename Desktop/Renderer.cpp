#include "Renderer.h"
#include <d3d11.h>
#include <dxgi.h>
#include <d3dcompiler.h>
#include <DirectXMath.h>
#include <wrl/client.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <stdexcept>
#include <map>
#include <vector>
#include <cstdio>

using Microsoft::WRL::ComPtr;
using namespace DirectX;
using namespace rl;
static const char* shader=
#include "World.hlsl.inl"
;
static void check(HRESULT hr){
    if(FAILED(hr)){
        char msg[72]; std::snprintf(msg,sizeof msg,"Graphics error 0x%08X",unsigned(hr));
        throw std::runtime_error(msg);
    }
}
static ComPtr<ID3DBlob> compile(const char* function,const char* profile){
    ComPtr<ID3DBlob> code,errors;
    HRESULT hr=D3DCompile(shader,strlen(shader),nullptr,nullptr,nullptr,function,profile,D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&code,&errors);
    if(FAILED(hr)&&errors) throw std::runtime_error((const char*)errors->GetBufferPointer());
    check(hr); return code;
}
static XMVECTOR v4(Vec a,float w=0){return XMVectorSet(float(a.x),float(a.y),float(a.z),w);}
static XMMATRIX matrix(const Basis& b){return XMMATRIX(v4(b.x),v4(b.y),v4(b.z),v4(b.p,1));}

struct Renderer::Impl {
    unsigned width,height;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<IDXGISwapChain> swap;
    ComPtr<ID3D11Texture2D> target,smoothTarget,shadowMap;
    ComPtr<ID3D11RenderTargetView> rtv;
    ComPtr<ID3D11DepthStencilView> depth,shadow;
    ComPtr<ID3D11ShaderResourceView> shadowSrv;
    ComPtr<ID3D11SamplerState> sample;
    ComPtr<ID3D11VertexShader> vs,skyVs,depthVs;
    ComPtr<ID3D11PixelShader> ps,skyPs;
    ComPtr<ID3D11InputLayout> layout;
    ComPtr<ID3D11Buffer> constants;
    ComPtr<ID3D11RasterizerState> raster;
    ComPtr<ID2D1Factory> factory;
    ComPtr<ID2D1RenderTarget> canvas;
    ComPtr<ID2D1SolidColorBrush> brush;
    ComPtr<IDWriteFactory> write;
    std::map<int,ComPtr<IDWriteTextFormat>> font;
    struct Buffer { ComPtr<ID3D11Buffer> vertices,indices; UINT count=0,vcap=0,icap=0; } gpu[PartCount];
    struct Params {XMMATRIX vp,model,sunVP; XMVECTOR eye,sun,rear,front,rx,ry,rz;} params;
    void init(HWND window);
    void upload(int i,const Mesh& mesh);
    void hud(const View& view,const Ride& ride,const Overlay& ui);
    void draw(const Scene& scene,const View& view,bool depthOnly);
};
void Renderer::Impl::init(HWND window) {
    DXGI_SWAP_CHAIN_DESC sc{};
    sc.BufferCount=2;sc.BufferDesc.Width=width;sc.BufferDesc.Height=height;
    sc.BufferDesc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;sc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sc.SampleDesc.Count=1; sc.OutputWindow=window; sc.Windowed=TRUE; sc.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
    HRESULT hr=E_FAIL;
    for(auto driver:{D3D_DRIVER_TYPE_HARDWARE,D3D_DRIVER_TYPE_WARP}){
        hr=D3D11CreateDeviceAndSwapChain(nullptr,driver,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,
           window?&sc:nullptr,window?swap.GetAddressOf():nullptr,&device,nullptr,&ctx);
        if(SUCCEEDED(hr))break;
    }
    check(hr);
    D3D11_TEXTURE2D_DESC t{};
    t.Width=width;t.Height=height;t.MipLevels=1;t.ArraySize=1;t.SampleDesc.Count=1;
    t.Format=sc.BufferDesc.Format;t.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
    if(swap)check(swap->GetBuffer(0,IID_PPV_ARGS(&target)));
    else check(device->CreateTexture2D(&t,nullptr,&target));
    UINT levels=0;
    if(SUCCEEDED(device->CheckMultisampleQualityLevels(t.Format,4,&levels))&&levels){
        t.SampleDesc.Count=4;
        t.BindFlags=D3D11_BIND_RENDER_TARGET;
        check(device->CreateTexture2D(&t,nullptr,&smoothTarget));
    }
    check(device->CreateRenderTargetView(smoothTarget?smoothTarget.Get():target.Get(),nullptr,&rtv));
    ComPtr<ID3D11Texture2D> z;
    t.Format=DXGI_FORMAT_D32_FLOAT;t.BindFlags=D3D11_BIND_DEPTH_STENCIL;
    check(device->CreateTexture2D(&t,nullptr,&z));
    check(device->CreateDepthStencilView(z.Get(),nullptr,&depth));
    t.SampleDesc.Count=1;t.Width=t.Height=2048;t.Format=DXGI_FORMAT_R32_TYPELESS;t.BindFlags|=D3D11_BIND_SHADER_RESOURCE;
    check(device->CreateTexture2D(&t,nullptr,&shadowMap));
    D3D11_DEPTH_STENCIL_VIEW_DESC ds{};
    ds.Format=DXGI_FORMAT_D32_FLOAT;ds.ViewDimension=D3D11_DSV_DIMENSION_TEXTURE2D;
    check(device->CreateDepthStencilView(shadowMap.Get(),&ds,&shadow));
    D3D11_SHADER_RESOURCE_VIEW_DESC sr{};
    sr.Format=DXGI_FORMAT_R32_FLOAT;sr.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;sr.Texture2D.MipLevels=1;
    check(device->CreateShaderResourceView(shadowMap.Get(),&sr,&shadowSrv));
    D3D11_SAMPLER_DESC samp{};
    samp.Filter=D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
    samp.AddressU=samp.AddressV=samp.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
    samp.ComparisonFunc=D3D11_COMPARISON_LESS_EQUAL;
    check(device->CreateSamplerState(&samp,&sample));
    D3D11_RASTERIZER_DESC rs{};
    rs.FillMode=D3D11_FILL_SOLID;rs.CullMode=D3D11_CULL_NONE;rs.DepthClipEnable=TRUE;rs.MultisampleEnable=TRUE;
    check(device->CreateRasterizerState(&rs,&raster));
    auto makeVS=[&](const char* name,ID3D11VertexShader** out){
        auto code=compile(name,"vs_5_0");
        check(device->CreateVertexShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,out));return code;
    };
    auto makePS=[&](const char* name,ID3D11PixelShader** out){
        auto code=compile(name,"ps_5_0");
        check(device->CreatePixelShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,out));
    };
    auto code=makeVS("mainVS",&vs);makeVS("skyVS",&skyVs);makeVS("depthVS",&depthVs);
    makePS("mainPS",&ps);makePS("skyPS",&skyPs);
    D3D11_INPUT_ELEMENT_DESC format[]={
        {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"COLOR",0,DXGI_FORMAT_R32_UINT,0,24,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"TEXCOORD",0,DXGI_FORMAT_R32_UINT,0,28,D3D11_INPUT_PER_VERTEX_DATA,0}};
    check(device->CreateInputLayout(format,4,code->GetBufferPointer(),code->GetBufferSize(),&layout));
    D3D11_BUFFER_DESC cb{};
    cb.ByteWidth=sizeof(Params);cb.Usage=D3D11_USAGE_DEFAULT;cb.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    check(device->CreateBuffer(&cb,nullptr,&constants));
    check(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf()));
    check(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(write.GetAddressOf())));
    ComPtr<IDXGISurface> surface;
    check(target.As(&surface));
    auto prop=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE),96,96);
    check(factory->CreateDxgiSurfaceRenderTarget(surface.Get(),&prop,&canvas));
    check(canvas->CreateSolidColorBrush(D2D1::ColorF(0xffffff),&brush));
    canvas->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
}
Renderer::Renderer(HWND window,unsigned w,unsigned h):impl(std::make_unique<Impl>()){
    impl->width=w;impl->height=h;impl->init(window);
}
Renderer::~Renderer()=default;
void Renderer::Impl::upload(int i,const Mesh& mesh){
    auto& buf=gpu[i];
    buf.count=UINT(mesh.indices.size());
    if(!buf.count)return;
    auto put=[&](ComPtr<ID3D11Buffer>& buffer,UINT& capacity,UINT bind,UINT size,const void* ptr){
        if(capacity<size) {
            D3D11_BUFFER_DESC desc{};
            desc.Usage=D3D11_USAGE_DYNAMIC;
            desc.ByteWidth=capacity=size+1024;
            desc.BindFlags=bind;desc.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
            check(device->CreateBuffer(&desc,nullptr,buffer.ReleaseAndGetAddressOf()));
        }
        D3D11_MAPPED_SUBRESOURCE dest{};
        check(ctx->Map(buffer.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&dest));
        memcpy(dest.pData,ptr,size);
        ctx->Unmap(buffer.Get(),0);
    };
    put(buf.vertices,buf.vcap,D3D11_BIND_VERTEX_BUFFER,UINT(mesh.vertices.size()*sizeof(Vertex)),mesh.vertices.data());
    put(buf.indices,buf.icap,D3D11_BIND_INDEX_BUFFER,buf.count*sizeof(uint32_t),mesh.indices.data());
}
void Renderer::upload(const Scene& scene,bool all) {
    for(int i=0;i<PartCount;++i)if(all||i==Rider||(i==Moving && !scene.fixedDrive))impl->upload(i,scene.parts[i]);
}
void Renderer::Impl::draw(const Scene& scene,const View& view,bool depthOnly){
    ctx->VSSetShader(depthOnly?depthVs.Get():vs.Get(),nullptr,0);
    ctx->PSSetShader(depthOnly?nullptr:ps.Get(),nullptr,0);
    ctx->IASetInputLayout(layout.Get());
    UINT stride=sizeof(Vertex),zero=0;
    for(int i=0;i<PartCount;++i){
        if(view.inspect&&(i==Rider||i==Helmet))continue;
        if(!depthOnly && view.cockpit && i==Helmet)continue;
        const auto& g=gpu[i];
        if(!g.count)continue;
        params.model=matrix(scene.frame[i]);
        ctx->UpdateSubresource(constants.Get(),0,nullptr,&params,0,0);
        ctx->IASetVertexBuffers(0,1,g.vertices.GetAddressOf(),&stride,&zero);
        ctx->IASetIndexBuffer(g.indices.Get(),DXGI_FORMAT_R32_UINT,0);
        ctx->DrawIndexed(g.count,0,0);
    }
}
void Renderer::render(const Scene& scene,const Camera& cam,const View& view,const Ride& ride,const Overlay& ui) {
    auto& a=*impl;
    auto ctx=a.ctx.Get();
    auto& p=a.params;
    double vfov=cam.fov*deg,aspect=double(a.width)/a.height;
    Vec forward=(cam.target-cam.eye).unit(), right=cross(cam.up,forward).unit(),up=cross(forward,right).unit();
    p.vp=XMMatrixLookAtLH(v4(cam.eye),v4(cam.target),v4(up))*XMMatrixPerspectiveFovLH(float(vfov),float(aspect),.035f,1400.f);
    p.eye=v4(cam.eye);
    Vec light=Vec{.64,.52,.86}.unit();
    p.sun=v4(light);
    Vec center=ride.s.pos;
    p.sunVP=XMMatrixLookAtLH(v4(center+light*25),v4(center),v4(Z))*XMMatrixOrthographicLH(14,14,.2f,58);
    p.rear=v4(scene.frame[RearWheel].p-Z*ride.bike().rearR);
    p.front=v4(scene.frame[FrontWheel].p-Z*ride.bike().frontR);
    p.rx=v4(right*(aspect*std::tan(vfov/2)));p.ry=v4(up*std::tan(vfov/2));p.rz=v4(forward);
    ctx->RSSetState(a.raster.Get());
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetConstantBuffers(0,1,a.constants.GetAddressOf());
    ctx->PSSetConstantBuffers(0,1,a.constants.GetAddressOf());
    D3D11_VIEWPORT viewport{0,0,2048,2048,0,1};
    ctx->RSSetViewports(1,&viewport);
    ID3D11ShaderResourceView* empty=nullptr;
    ctx->PSSetShaderResources(0,1,&empty);
    ctx->OMSetRenderTargets(0,nullptr,a.shadow.Get());
    ctx->ClearDepthStencilView(a.shadow.Get(),D3D11_CLEAR_DEPTH,1,0);
    a.draw(scene,view,true);
    viewport.Width=float(a.width);viewport.Height=float(a.height);
    ctx->RSSetViewports(1,&viewport);
    ctx->OMSetRenderTargets(1,a.rtv.GetAddressOf(),nullptr);
    ctx->IASetInputLayout(nullptr);
    ctx->VSSetShader(a.skyVs.Get(),nullptr,0);ctx->PSSetShader(a.skyPs.Get(),nullptr,0);
    ctx->Draw(3,0);
    ctx->OMSetRenderTargets(1,a.rtv.GetAddressOf(),a.depth.Get());
    ctx->ClearDepthStencilView(a.depth.Get(),D3D11_CLEAR_DEPTH,1,0);
    ctx->PSSetShaderResources(0,1,a.shadowSrv.GetAddressOf());
    ctx->PSSetSamplers(0,1,a.sample.GetAddressOf());
    a.draw(scene,view,false);
    ctx->OMSetRenderTargets(0,nullptr,nullptr);
    if(a.smoothTarget)ctx->ResolveSubresource(a.target.Get(),0,a.smoothTarget.Get(),0,DXGI_FORMAT_B8G8R8A8_UNORM);
    if(!ui.hidden || ui.paused)a.hud(view,ride,ui);
    if(a.swap)check(a.swap->Present(1,0));
}
void Renderer::save(const wchar_t* path) {
    auto& a=*impl;
    D3D11_TEXTURE2D_DESC desc{};
    a.target->GetDesc(&desc);
    desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;
    ComPtr<ID3D11Texture2D> t;check(a.device->CreateTexture2D(&desc,nullptr,&t));
    a.ctx->CopyResource(t.Get(),a.target.Get());
    D3D11_MAPPED_SUBRESOURCE data{};
    check(a.ctx->Map(t.Get(),0,D3D11_MAP_READ,0,&data));
    ComPtr<IWICImagingFactory> wic;
    check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)));
    ComPtr<IWICStream> stream;check(wic->CreateStream(&stream));check(stream->InitializeFromFilename(path,GENERIC_WRITE));
    ComPtr<IWICBitmapEncoder> enc;check(wic->CreateEncoder(GUID_ContainerFormatPng,nullptr,&enc));
    check(enc->Initialize(stream.Get(),WICBitmapEncoderNoCache));
    ComPtr<IWICBitmapFrameEncode> frame;check(enc->CreateNewFrame(&frame,nullptr));check(frame->Initialize(nullptr));
    check(frame->SetSize(a.width,a.height));
    WICPixelFormatGUID fmt=GUID_WICPixelFormat32bppBGRA;
    check(frame->SetPixelFormat(&fmt));
    std::vector<BYTE> pixels(data.RowPitch*a.height);
    memcpy(pixels.data(),data.pData,pixels.size());
    for(unsigned y=0;y<a.height;y++){
        auto ptr=pixels.data()+data.RowPitch*y;
        for(unsigned x=0;x<a.width;x++) ptr[x*4+3]=255;
    }
    check(frame->WritePixels(a.height,data.RowPitch,data.RowPitch*a.height,pixels.data()));
    check(frame->Commit());check(enc->Commit());
    a.ctx->Unmap(t.Get(),0);
}
#include "Hud.inl"
