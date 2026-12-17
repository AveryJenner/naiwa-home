#pragma once
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <stdexcept>
#include <cstdio>
#include <string>
#include "skin.h"
namespace pet {
using Microsoft::WRL::ComPtr;
constexpr int W=840,H=840;
struct Asset {const unsigned char* data;size_t size;};
inline Asset asset(int id){
 HRSRC r=FindResourceW(nullptr,MAKEINTRESOURCEW(id),MAKEINTRESOURCEW(10));
 if(!r)throw std::runtime_error("Missing embedded asset");
 const size_t size=SizeofResource(nullptr,r);
 const auto* data=static_cast<const unsigned char*>(LockResource(LoadResource(nullptr,r)));
 if(!data||!size)throw std::runtime_error("Cannot load embedded asset");
 return {data,size};
}
inline void ensure(HRESULT r){
 if(FAILED(r)){char msg[128];sprintf_s(msg,"D3D11 failure %08x",unsigned(r));throw std::runtime_error(msg);}
}
struct Draw {
 Mesh m;
 ComPtr<ID3D11Device> d;
 ComPtr<ID3D11DeviceContext> ctx;
 ComPtr<ID3D11VertexShader> cam,light;
 ComPtr<ID3D11PixelShader> ps;
 ComPtr<ID3D11InputLayout> layout;
 ComPtr<ID3D11Texture2D> color,resolved,cpu,depth,shadow,atlas;
 ComPtr<ID3D11RenderTargetView> target;
 ComPtr<ID3D11DepthStencilView> zview,sview;
 ComPtr<ID3D11ShaderResourceView> map,texture;
 ComPtr<ID3D11Buffer> vertices,indices;
 ComPtr<ID3D11SamplerState> basic,cmp;
 ComPtr<ID3D11RasterizerState> raster,outerRaster;
 unsigned samples=4;
 bool software=false;
 ComPtr<ID3DBlob> compile(const char* entry,const char* stage){
  ComPtr<ID3DBlob> code,log;
  const auto src=asset(102);
  HRESULT r=D3DCompile(src.data,src.size,"matte.hlsl",nullptr,nullptr,entry,stage,D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&code,&log);
  if(FAILED(r)&&log)throw std::runtime_error(std::string(
    static_cast<const char*>(log->GetBufferPointer()),log->GetBufferSize()));
  ensure(r);return code;
 }
 static Mesh loadMesh(const Cage& cage){
  const auto model=asset(101);
  return Mesh(model.data,model.size,cage);
 }
 Draw(const Cage& cage):m(loadMesh(cage)){
  auto create=[&](D3D_DRIVER_TYPE driver){return D3D11CreateDevice(nullptr,driver,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&d,nullptr,&ctx);};
  if(FAILED(create(D3D_DRIVER_TYPE_HARDWARE))){software=true;ensure(create(D3D_DRIVER_TYPE_WARP));}
  for(auto fmt:{DXGI_FORMAT_B8G8R8A8_UNORM,DXGI_FORMAT_D32_FLOAT}){
   UINT n=0;d->CheckMultisampleQualityLevels(fmt,4,&n);if(!n)samples=1;
  }
  auto vs=compile("cameraVS","vs_5_0"),ls=compile("lightVS","vs_5_0"),fs=compile("shade","ps_5_0");
  ensure(d->CreateVertexShader(vs->GetBufferPointer(),vs->GetBufferSize(),nullptr,&cam));
  ensure(d->CreateVertexShader(ls->GetBufferPointer(),ls->GetBufferSize(),nullptr,&light));
  ensure(d->CreatePixelShader(fs->GetBufferPointer(),fs->GetBufferSize(),nullptr,&ps));
  D3D11_INPUT_ELEMENT_DESC desc[]={{"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0},{"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12},
       {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,24},{"TEXCOORD",1,DXGI_FORMAT_R32_FLOAT,0,32}};
  ensure(d->CreateInputLayout(desc,4,vs->GetBufferPointer(),vs->GetBufferSize(),&layout));
  D3D11_BUFFER_DESC b{};b.ByteWidth=UINT(m.data.size()*sizeof(Vertex));b.Usage=D3D11_USAGE_DYNAMIC;b.BindFlags=D3D11_BIND_VERTEX_BUFFER;b.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
  ensure(d->CreateBuffer(&b,nullptr,&vertices));
  b.ByteWidth=UINT(m.tri.size()*4);b.Usage=D3D11_USAGE_IMMUTABLE;b.BindFlags=D3D11_BIND_INDEX_BUFFER;b.CPUAccessFlags=0;
  D3D11_SUBRESOURCE_DATA initial{m.tri.data()};ensure(d->CreateBuffer(&b,&initial,&indices));
  D3D11_TEXTURE2D_DESC td{};td.Width=W;td.Height=H;td.ArraySize=td.MipLevels=1;td.SampleDesc.Count=samples;
  td.Format=DXGI_FORMAT_B8G8R8A8_UNORM;td.BindFlags=D3D11_BIND_RENDER_TARGET;
  ensure(d->CreateTexture2D(&td,nullptr,&color));ensure(d->CreateRenderTargetView(color.Get(),nullptr,&target));
  td.BindFlags=D3D11_BIND_DEPTH_STENCIL;td.Format=DXGI_FORMAT_D32_FLOAT;
  ensure(d->CreateTexture2D(&td,nullptr,&depth));ensure(d->CreateDepthStencilView(depth.Get(),nullptr,&zview));
  td.Format=DXGI_FORMAT_B8G8R8A8_UNORM;td.SampleDesc.Count=1;td.BindFlags=0;
  if(samples>1)ensure(d->CreateTexture2D(&td,nullptr,&resolved));
  td.Usage=D3D11_USAGE_STAGING;td.CPUAccessFlags=D3D11_CPU_ACCESS_READ;ensure(d->CreateTexture2D(&td,nullptr,&cpu));
  td.Width=td.Height=1024;td.Usage=D3D11_USAGE_DEFAULT;td.CPUAccessFlags=0;td.Format=DXGI_FORMAT_R32_TYPELESS;
  td.BindFlags=D3D11_BIND_DEPTH_STENCIL|D3D11_BIND_SHADER_RESOURCE;
  ensure(d->CreateTexture2D(&td,nullptr,&shadow));
  D3D11_DEPTH_STENCIL_VIEW_DESC ds{};ds.Format=DXGI_FORMAT_D32_FLOAT;ds.ViewDimension=D3D11_DSV_DIMENSION_TEXTURE2D;
  ensure(d->CreateDepthStencilView(shadow.Get(),&ds,&sview));
  D3D11_SHADER_RESOURCE_VIEW_DESC sv{};sv.Format=DXGI_FORMAT_R32_FLOAT;sv.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;sv.Texture2D.MipLevels=1;
  ensure(d->CreateShaderResourceView(shadow.Get(),&sv,&map));
  td.Width=td.Height=512;td.Format=DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;td.BindFlags=D3D11_BIND_SHADER_RESOURCE;
  initial={m.texture,512*4,0};ensure(d->CreateTexture2D(&td,&initial,&atlas));ensure(d->CreateShaderResourceView(atlas.Get(),nullptr,&texture));
  D3D11_SAMPLER_DESC sd{};sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
  sd.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;sd.ComparisonFunc=D3D11_COMPARISON_NEVER;sd.MaxLOD=1;
  ensure(d->CreateSamplerState(&sd,&basic));
  sd.Filter=D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;sd.ComparisonFunc=D3D11_COMPARISON_LESS_EQUAL;
  ensure(d->CreateSamplerState(&sd,&cmp));
  D3D11_RASTERIZER_DESC rd{};rd.FillMode=D3D11_FILL_SOLID;rd.CullMode=D3D11_CULL_NONE;rd.DepthClipEnable=TRUE;rd.MultisampleEnable=TRUE;
  ensure(d->CreateRasterizerState(&rd,&raster));
  // Exported exterior faces have counterclockwise winding in screen space.
  rd.FrontCounterClockwise=TRUE;rd.CullMode=D3D11_CULL_BACK;
  ensure(d->CreateRasterizerState(&rd,&outerRaster));
 }
 void paint(const Scene& sc,unsigned* dst,float gaze=1){
  m.deform(sc,gaze);D3D11_MAPPED_SUBRESOURCE a{};
  ensure(ctx->Map(vertices.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&a));memcpy(a.pData,m.data.data(),m.data.size()*sizeof(Vertex));ctx->Unmap(vertices.Get(),0);
  UINT stride=sizeof(Vertex),z=0,nt=UINT(m.tri.size());
  ctx->IASetInputLayout(layout.Get());ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
  ctx->IASetVertexBuffers(0,1,vertices.GetAddressOf(),&stride,&z);ctx->IASetIndexBuffer(indices.Get(),DXGI_FORMAT_R32_UINT,0);
  ctx->RSSetState(raster.Get());
  D3D11_VIEWPORT vp={0,0,1024,1024,0,1};
  ID3D11ShaderResourceView* none=nullptr;ctx->PSSetShaderResources(1,1,&none);
  ctx->RSSetViewports(1,&vp);ctx->OMSetRenderTargets(0,nullptr,sview.Get());ctx->ClearDepthStencilView(sview.Get(),D3D11_CLEAR_DEPTH,1,0);
  ctx->VSSetShader(light.Get(),nullptr,0);ctx->PSSetShader(nullptr,nullptr,0);ctx->DrawIndexed(nt,0,0);
  const float clear[4]={};
  vp.Width=W;vp.Height=H;
  ctx->RSSetViewports(1,&vp);ctx->OMSetRenderTargets(1,target.GetAddressOf(),zview.Get());
  ctx->ClearRenderTargetView(target.Get(),clear);ctx->ClearDepthStencilView(zview.Get(),D3D11_CLEAR_DEPTH,1,0);
  ctx->VSSetShader(cam.Get(),nullptr,0);ctx->PSSetShader(ps.Get(),nullptr,0);
  ctx->PSSetShaderResources(0,1,texture.GetAddressOf());ctx->PSSetShaderResources(1,1,map.GetAddressOf());
  ctx->PSSetSamplers(0,1,basic.GetAddressOf());ctx->PSSetSamplers(1,1,cmp.GetAddressOf());
  // The contiguous frog indices include body, lip material and attached eyes.
  // Only those camera draws switch to exterior faces.
  ctx->DrawIndexed(m.frogIndexStart,0,0);
  ctx->RSSetState(outerRaster.Get());
  ctx->DrawIndexed(m.frogIndexEnd-m.frogIndexStart,m.frogIndexStart,0);
  ctx->RSSetState(raster.Get());
  ctx->DrawIndexed(nt-m.frogIndexEnd,m.frogIndexEnd,0);
  ctx->OMSetRenderTargets(0,nullptr,nullptr);
  // Resolve transparent samples to premultiplied BGRA for the layered window.
  if(samples>1){ctx->ResolveSubresource(resolved.Get(),0,color.Get(),0,DXGI_FORMAT_B8G8R8A8_UNORM);ctx->CopyResource(cpu.Get(),resolved.Get());}
  else ctx->CopyResource(cpu.Get(),color.Get());
  ensure(ctx->Map(cpu.Get(),0,D3D11_MAP_READ,0,&a));
  for(int y=0;y<H;y++)memcpy(dst+y*W,(char*)a.pData+y*a.RowPitch,W*4);
  ctx->Unmap(cpu.Get(),0);
 }
 // Orthographic ray pick against the last rendered triangles. Preserve the
 // nearest visible part, so a hand over the handle counts as the rider.
 int pick(float x,float y)const{
  V eye{-.602f,.272f,.7506f},ax{.78f,0,.62578f},ay=cross(eye,ax);
  V origin=ax*(x-435)+ay*(713-y);
  float best=-1.e6f;int result=-1;
  for(size_t j=0;j<m.tri.size();j+=3){
   const auto& a=m.data[m.tri[j]];V u=m.data[m.tri[j+1]].p-a.p,v=m.data[m.tri[j+2]].p-a.p;
   V r=origin-a.p,n=cross(eye,v);float det=dot(n,u);if(fabsf(det)<1.e-6f)continue;
   float l=dot(n,r)/det,h=dot(cross(r,u),eye)/det;
   if(l<0||h<0||l+h>1)continue;
   float d=dot(a.p+u*l+v*h,eye);if(d>best){best=d;result=int(a.part);}
  }
  return result;
 }
};
// Shadow lives in its own click-through window beneath the model.
constexpr int SW=560,SH=126,SX=155,SY=652;
inline void ground(const State& s,unsigned* p){
 float lean=-132*s.horse.q;
 const float recede=30.f*sinf(s.depth.q);
 for(int y=0;y<SH;++y)for(int x=0;x<SW;++x){
  float a=float(x-280),b=float(y-61);
  float d=State::sq(a/78)+State::sq(b/18);
  float e=State::sq((a-lean-14)/151)+State::sq((b+4-recede)/26);
  unsigned alpha=unsigned(102*expf(-d*1.44f)+(43-15*s.heave.q)*expf(-e*1.29f));
  p[y*SW+x]=alpha<<24;
 }
}
}