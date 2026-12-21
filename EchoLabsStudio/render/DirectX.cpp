#include "render/Scene.h"
#ifdef Q_OS_WIN
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <cstring>
namespace cls {
using Microsoft::WRL::ComPtr;
struct Light {float x,y,glow,fade,scale,tint[3];};
class Effects final:public DirectX {
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<ID3D11Texture2D> background,foreground,target,staging;
    ComPtr<ID3D11ShaderResourceView> bgView,fgView;
    ComPtr<ID3D11RenderTargetView> rt;
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11Buffer> constants;
public:
    bool init(const QImage &base) {
        D3D_FEATURE_LEVEL level=D3D_FEATURE_LEVEL_11_0;
        if(FAILED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
            &level,1,D3D11_SDK_VERSION,dev.GetAddressOf(),nullptr,ctx.GetAddressOf())))return false;
        QFile file(":/render/blood.hlsl");if(!file.open(QIODevice::ReadOnly))return false;
        QByteArray src=file.readAll();
        ComPtr<ID3DBlob> v,p;
        if(FAILED(D3DCompile(src.constData(),src.size(),"blood",nullptr,nullptr,"vsMain","vs_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,v.GetAddressOf(),nullptr))||
           FAILED(D3DCompile(src.constData(),src.size(),"blood",nullptr,nullptr,"psMain","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,p.GetAddressOf(),nullptr)))return false;
        if(FAILED(dev->CreateVertexShader(v->GetBufferPointer(),v->GetBufferSize(),nullptr,vs.GetAddressOf()))||
           FAILED(dev->CreatePixelShader(p->GetBufferPointer(),p->GetBufferSize(),nullptr,ps.GetAddressOf())))return false;
        D3D11_TEXTURE2D_DESC d={};d.Width=base.width();d.Height=base.height();d.MipLevels=d.ArraySize=d.SampleDesc.Count=1;
        d.Format=DXGI_FORMAT_B8G8R8A8_UNORM;d.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA data={base.constBits(),UINT(base.bytesPerLine()),0};
        if(FAILED(dev->CreateTexture2D(&d,&data,background.GetAddressOf()))||
           FAILED(dev->CreateTexture2D(&d,nullptr,foreground.GetAddressOf()))||
           FAILED(dev->CreateShaderResourceView(background.Get(),nullptr,bgView.GetAddressOf()))||
           FAILED(dev->CreateShaderResourceView(foreground.Get(),nullptr,fgView.GetAddressOf())))return false;
        d.BindFlags=D3D11_BIND_RENDER_TARGET;
        if(FAILED(dev->CreateTexture2D(&d,nullptr,target.GetAddressOf()))||
           FAILED(dev->CreateRenderTargetView(target.Get(),nullptr,rt.GetAddressOf())))return false;
        d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        if(FAILED(dev->CreateTexture2D(&d,nullptr,staging.GetAddressOf())))return false;
        D3D11_BUFFER_DESC b={};b.ByteWidth=sizeof(Light);b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        if(FAILED(dev->CreateBuffer(&b,nullptr,constants.GetAddressOf())))return false;
        D3D11_VIEWPORT viewport={0,0,float(d.Width),float(d.Height),0,1};
        ctx->RSSetViewports(1,&viewport);
        ctx->OMSetRenderTargets(1,rt.GetAddressOf(),nullptr);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vs.Get(),nullptr,0);ctx->PSSetShader(ps.Get(),nullptr,0);
        ctx->PSSetConstantBuffers(0,1,constants.GetAddressOf());
        return true;
    }
    bool composite(const QImage &layer,const Cursor &tip,QImage &out) override {
        Light light={tip.x,tip.y,tip.intensity,tip.fade,layer.width()/1080.f,{tip.r,tip.g,tip.b}};
        ctx->UpdateSubresource(constants.Get(),0,nullptr,&light,0,0);
        ctx->UpdateSubresource(foreground.Get(),0,nullptr,layer.constBits(),UINT(layer.bytesPerLine()),0);
        ID3D11ShaderResourceView *views[]={bgView.Get(),fgView.Get()};
        ctx->PSSetShaderResources(0,2,views);ctx->Draw(3,0);
        ctx->CopyResource(staging.Get(),target.Get());
        D3D11_MAPPED_SUBRESOURCE map;
        if(FAILED(ctx->Map(staging.Get(),0,D3D11_MAP_READ,0,&map)))return false;
        out=QImage(layer.size(),QImage::Format_ARGB32_Premultiplied);
        if(!out.isNull())for(int y=0;y<out.height();++y)
            std::memcpy(out.scanLine(y),static_cast<const uchar*>(map.pData)+y*map.RowPitch,out.bytesPerLine());
        ctx->Unmap(staging.Get(),0);
        return !out.isNull();
    }
};
std::unique_ptr<DirectX> DirectX::create(const QImage &base){
    if(qEnvironmentVariable("CLS_RENDER")=="cpu")return {};
    auto gpu=std::make_unique<Effects>();
    if(gpu->init(base))return gpu;
    note("D3D11 unavailable, using software renderer");return {};
}
}
#else
namespace cls { std::unique_ptr<DirectX> DirectX::create(const QImage &){return {};} }
#endif
