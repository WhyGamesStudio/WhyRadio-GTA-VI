#pragma once
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#include <propvarutil.h>
#pragma comment(lib,"mfplat.lib")
#pragma comment(lib,"mfreadwrite.lib")
#pragma comment(lib,"mfuuid.lib")
// This reader lives on the playback worker. The device callback only touches
// the SPSC buffer. No disk cache, shell calls or conversion of the source file.
static bool mp4Content(const fs::path& file){
    ifstream in(file,ios::binary);
    char header[8]{};
    return in.read(header,8)&&memcmp(header+4,"ftyp",4)==0;
}
class M4A {
    template<class T>using Ptr=Microsoft::WRL::ComPtr<T>;
    Ptr<IMFSourceReader> reader;
    ma_pcm_rb rb{};
    UINT32 channels=0,rate=0;
    bool mf=false,com=false,eos=false;
    ma_uint64 written=0;
    LONGLONG seekTime=0;
    bool openAudio(const fs::path& file){
        if(lower(file.extension().wstring())==L".m4a")
            return SUCCEEDED(MFCreateSourceReaderFromURL(file.c_str(),nullptr,&reader));
        // ISO BMFF audio saved as .mp3. Hint the container without changing the source.
        Ptr<IMFByteStream> stream;
        Ptr<IMFAttributes> attrs;
        if(FAILED(MFCreateFile(MF_ACCESSMODE_READ,MF_OPENMODE_FAIL_IF_NOT_EXIST,MF_FILEFLAGS_NONE,
                               file.c_str(),&stream))||FAILED(stream.As(&attrs)))return false;
        attrs->SetString(MF_BYTESTREAM_CONTENT_TYPE,L"audio/mp4");
        attrs->SetString(MF_BYTESTREAM_ORIGIN_NAME,L"track.m4a");
        return SUCCEEDED(MFCreateSourceReaderFromByteStream(stream.Get(),nullptr,&reader));
    }
    bool read(){
        Ptr<IMFSample> sample;
        DWORD flags=0;LONGLONG timestamp=0;
        HRESULT hr=reader->ReadSample(MF_SOURCE_READER_FIRST_AUDIO_STREAM,0,nullptr,&flags,&timestamp,&sample);
        if(FAILED(hr)||(flags&(MF_SOURCE_READERF_ERROR|MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED)))return false;
        eos=(flags&MF_SOURCE_READERF_ENDOFSTREAM)!=0;
        if(!sample)return true;
        Ptr<IMFMediaBuffer> data;
        BYTE* ptr=nullptr;DWORD bytes=0;
        if(FAILED(sample->ConvertToContiguousBuffer(&data))||FAILED(data->Lock(&ptr,nullptr,&bytes)))return false;
        DWORD step=channels*2;
        ma_uint32 remaining=bytes/step;
        if(seekTime>0&&timestamp<seekTime){
            auto skip=ma_uint32(min<LONGLONG>(remaining,(seekTime-timestamp)*rate/10000000));
            remaining-=skip;ptr+=skip*step;
        }
        if(remaining)seekTime=0;
        while(remaining){
            void* dst=nullptr;auto frames=remaining;
            if(ma_pcm_rb_acquire_write(&rb,&frames,&dst)!=MA_SUCCESS||!frames)break;
            memcpy(dst,ptr,frames*step);
            ma_pcm_rb_commit_write(&rb,frames);
            written+=frames;ptr+=frames*step;remaining-=frames;
        }
        data->Unlock();return remaining==0;
    }
public:
    bool active=false;
    ma_uint64 position(){return written-ma_pcm_rb_available_read(&rb);}
    bool pump(){
        for(int i=0;i<96&&!eos&&ma_pcm_rb_available_read(&rb)<rate/2;++i){
            if(!read()){eos=true;break;}
        }
        return !eos||ma_pcm_rb_available_read(&rb)>0;
    }
    bool start(const fs::path& file,ma_uint64 cursor,ma_engine* engine,ma_sound* sound){
        if(startSource(file,cursor,engine,sound))return true;
        release();
        // A remuxed copy can repair a fragmented container without editing the track.
        WIN32_FILE_ATTRIBUTE_DATA attrs{};
        PWSTR local=nullptr;
        if(!GetFileAttributesExW(file.c_str(),GetFileExInfoStandard,&attrs)||
           FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&local)))return false;
        const auto size=(u64(attrs.nFileSizeHigh)<<32)|attrs.nFileSizeLow;
        const auto time=(u64(attrs.ftLastWriteTime.dwHighDateTime)<<32)|attrs.ftLastWriteTime.dwLowDateTime;
        auto repaired=fs::path(local)/"WhyRadio"/"Audio"/(to_string(size)+"-"+to_string(time))/
                      (file.filename().wstring()+L".m4a");
        CoTaskMemFree(local);
        error_code ec;
        if(!fs::is_regular_file(repaired,ec))return false;
        if(!startSource(repaired,cursor,engine,sound))return false;
        note("Using compatible AAC copy: %s",utf(file.filename()).c_str());
        return true;
    }
    bool initMF(){
        if(!mf){
            if(!com)com=SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED));
            mf=SUCCEEDED(MFStartup(MF_VERSION));
        }
        return mf;
    }
    bool measure(Track& t){
        if(!initMF())return false;
        reader.Reset();
        if(!openAudio(t.path))return false;
        PROPVARIANT v{};
        Ptr<IMFMediaType> format;
        if(SUCCEEDED(reader->GetPresentationAttribute(MF_SOURCE_READER_MEDIASOURCE,MF_PD_DURATION,&v))&&
           v.vt==VT_UI8&&SUCCEEDED(reader->GetNativeMediaType(MF_SOURCE_READER_FIRST_AUDIO_STREAM,0,&format))){
            t.rate=MFGetAttributeUINT32(format.Get(),MF_MT_AUDIO_SAMPLES_PER_SECOND,0);
            if(t.rate&&v.uhVal.QuadPart<=8640000000000ULL)t.ms=v.uhVal.QuadPart/10000;
        }
        PropVariantClear(&v);reader.Reset();
        return t.ms>0;
    }
    bool startSource(const fs::path& file,ma_uint64 cursor,ma_engine* engine,ma_sound* sound){
        if(!initMF())return false;
        Ptr<IMFMediaType> format,actual;
        if(!openAudio(file)||
           FAILED(reader->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS,FALSE))||
           FAILED(reader->SetStreamSelection(MF_SOURCE_READER_FIRST_AUDIO_STREAM,TRUE))||
           FAILED(MFCreateMediaType(&format)))return false;
        format->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Audio);
        format->SetGUID(MF_MT_SUBTYPE,MFAudioFormat_PCM);
        format->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE,16);
        if(FAILED(reader->SetCurrentMediaType(MF_SOURCE_READER_FIRST_AUDIO_STREAM,nullptr,format.Get()))||
           FAILED(reader->GetCurrentMediaType(MF_SOURCE_READER_FIRST_AUDIO_STREAM,&actual)))return false;
        channels=MFGetAttributeUINT32(actual.Get(),MF_MT_AUDIO_NUM_CHANNELS,0);
        rate=MFGetAttributeUINT32(actual.Get(),MF_MT_AUDIO_SAMPLES_PER_SECOND,0);
        if(!channels||channels>8||rate<8000||rate>192000||
           MFGetAttributeUINT32(actual.Get(),MF_MT_AUDIO_BITS_PER_SAMPLE,0)!=16)return false;
        written=0;seekTime=0;eos=false;
        if(cursor){
            PROPVARIANT pos{};pos.vt=VT_I8;pos.hVal.QuadPart=cursor*10000000/rate;
            // If a source is not seekable, discard decoded frames until the target.
            reader->SetCurrentPosition(GUID_NULL,pos);
            seekTime=pos.hVal.QuadPart;written=cursor;
        }
        if(ma_pcm_rb_init(ma_format_s16,channels,rate*2,nullptr,nullptr,&rb)!=MA_SUCCESS)return false;
        active=true;ma_pcm_rb_set_sample_rate(&rb,rate);
        return pump()&&ma_sound_init_from_data_source(engine,&rb,MA_SOUND_FLAG_NO_SPATIALIZATION,nullptr,sound)==MA_SUCCESS;
    }
    void release(){
        if(active)ma_pcm_rb_uninit(&rb);
        active=false;reader.Reset();
    }
    ~M4A(){release();if(mf)MFShutdown();if(com)CoUninitialize();}
};
