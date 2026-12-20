#pragma once
#include <wincodec.h>
#pragma comment(lib,"windowscodecs.lib")
template<class T>using ComImage=Microsoft::WRL::ComPtr<T>;
struct ImageCOM {
    HRESULT init=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    ~ImageCOM(){if(SUCCEEDED(init))CoUninitialize();}
};
bool makeTile(const fs::path& input,const fs::path& output){
    ImageCOM runtime;
    ComImage<IWICImagingFactory> wic;
    ComImage<IWICBitmapDecoder> decoder;
    ComImage<IWICBitmapFrameDecode> frame;
    ComImage<IWICBitmapClipper> crop;
    ComImage<IWICBitmapScaler> scaled;
    ComImage<IWICStream> file;
    ComImage<IWICBitmapEncoder> enc;
    ComImage<IWICBitmapFrameEncode> pic;
    UINT w=0,h=0;
    if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)))||
        FAILED(wic->CreateDecoderFromFilename(input.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&decoder))||
        FAILED(decoder->GetFrame(0,&frame))||FAILED(frame->GetSize(&w,&h))||!w||!h||w>16384||h>16384)return false;
    int side=int(min(w,h));
    WICRect box{(int(w)-side)/2,(int(h)-side)/2,side,side};
    WICPixelFormatGUID fmt=GUID_WICPixelFormat32bppBGRA;
    return SUCCEEDED(wic->CreateBitmapClipper(&crop))&&SUCCEEDED(crop->Initialize(frame.Get(),&box))
        &&SUCCEEDED(wic->CreateBitmapScaler(&scaled))&&SUCCEEDED(scaled->Initialize(crop.Get(),512,512,WICBitmapInterpolationModeFant))
        &&SUCCEEDED(wic->CreateStream(&file))&&SUCCEEDED(file->InitializeFromFilename(output.c_str(),GENERIC_WRITE))
        &&SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng,nullptr,&enc))
        &&SUCCEEDED(enc->Initialize(file.Get(),WICBitmapEncoderNoCache))&&SUCCEEDED(enc->CreateNewFrame(&pic,nullptr))
        &&SUCCEEDED(pic->Initialize(nullptr))&&SUCCEEDED(pic->SetSize(512,512))&&SUCCEEDED(pic->SetPixelFormat(&fmt))
        &&SUCCEEDED(pic->WriteSource(scaled.Get(),nullptr))&&SUCCEEDED(pic->Commit())&&SUCCEEDED(enc->Commit());
}
