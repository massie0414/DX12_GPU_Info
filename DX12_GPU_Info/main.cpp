#include <Windows.h>
#include <dxgi1_4.h>
#include <wrl/client.h>

#include <cstdint>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

using Microsoft::WRL::ComPtr;

namespace
{
// コンソールにはUTF-8で表示し、終了時に元のコードページに戻す。
// リダイレクト先にもUTF-8で書き込む。
class Utf8Console final
{
public:
    Utf8Console() : previousCodePage_(GetConsoleOutputCP())
    {
        if (previousCodePage_ != 0)
        {
            SetConsoleOutputCP(CP_UTF8);
        }
    }

    ~Utf8Console()
    {
        std::cout.flush();
        std::cerr.flush();
        if (previousCodePage_ != 0)
        {
            SetConsoleOutputCP(previousCodePage_);
        }
    }

    Utf8Console(const Utf8Console&) = delete;
    Utf8Console& operator=(const Utf8Console&) = delete;

private:
    UINT previousCodePage_;
};

std::string ToUtf8(const wchar_t* text)
{
    const int size = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
    if (size == 0)
    {
        return "(文字列を変換できません)";
    }

    std::string result(static_cast<std::size_t>(size), '\0');
    if (WideCharToMultiByte(CP_UTF8, 0, text, -1, result.data(), size, nullptr, nullptr) == 0)
    {
        return "(文字列を変換できません)";
    }
    result.pop_back(); // 終端のNULはstd::stringの内容に含めない。
    return result;
}

std::string Hex(std::uint32_t value, int width = 8)
{
    std::ostringstream stream;
    stream << "0x" << std::hex << std::uppercase << std::setfill('0')
           << std::setw(width) << value;
    return stream.str();
}

std::string MemorySize(std::uint64_t bytes)
{
    constexpr double bytesPerMiB = 1024.0 * 1024.0;
    constexpr double bytesPerGiB = bytesPerMiB * 1024.0;
    std::ostringstream stream;
    stream << std::fixed << std::setprecision(2)
           << static_cast<double>(bytes) / bytesPerGiB << " GiB ("
           << static_cast<double>(bytes) / bytesPerMiB << " MiB)";
    return stream.str();
}

const char* VendorName(UINT vendorId)
{
    switch (vendorId)
    {
    case 0x10DE: return "NVIDIA";
    case 0x1002: return "AMD";
    case 0x8086: return "Intel";
    case 0x1414: return "Microsoft";
    default: return "その他 / 不明";
    }
}

void PrintMemorySegment(IDXGIAdapter3* adapter, DXGI_MEMORY_SEGMENT_GROUP segment,
                        const char* label)
{
    DXGI_QUERY_VIDEO_MEMORY_INFO info{};
    // 連結された複数GPUノードを持つアダプターでも、ここではノード0を照会する。
    const HRESULT hr = adapter->QueryVideoMemoryInfo(0, segment, &info);
    std::cout << "    " << label << '\n';
    if (FAILED(hr))
    {
        std::cout << "      取得不可 (HRESULT=" << Hex(static_cast<std::uint32_t>(hr)) << ")\n";
        return;
    }

    std::cout << "      このプロセスのメモリ予算 : " << MemorySize(info.Budget) << '\n'
              << "      このプロセスの現在使用量 : " << MemorySize(info.CurrentUsage) << '\n';
}

void PrintProcessMemory(const ComPtr<IDXGIAdapter1>& adapter)
{
    std::cout << "  プロセス別メモリ情報 (ノード0)\n";
    ComPtr<IDXGIAdapter3> adapter3;
    const HRESULT hr = adapter.As(&adapter3);
    if (FAILED(hr))
    {
        std::cout << "    IDXGIAdapter3を利用できません (HRESULT="
                  << Hex(static_cast<std::uint32_t>(hr)) << ")\n";
        return;
    }

    PrintMemorySegment(adapter3.Get(), DXGI_MEMORY_SEGMENT_GROUP_LOCAL, "ローカル");
    PrintMemorySegment(adapter3.Get(), DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL, "非ローカル");
}

bool PrintOutputs(IDXGIAdapter1* adapter)
{
    std::cout << "  ディスプレイ出力\n";
    bool success = true;
    for (UINT index = 0; ; ++index)
    {
        ComPtr<IDXGIOutput> output;
        HRESULT hr = adapter->EnumOutputs(index, output.GetAddressOf());
        if (hr == DXGI_ERROR_NOT_FOUND)
        {
            if (index == 0)
            {
                std::cout << "    なし\n";
            }
            return success;
        }
        if (FAILED(hr))
        {
            std::cerr << "    EnumOutputsに失敗 (HRESULT="
                      << Hex(static_cast<std::uint32_t>(hr)) << ")\n";
            return false;
        }

        DXGI_OUTPUT_DESC desc{};
        hr = output->GetDesc(&desc);
        if (FAILED(hr))
        {
            std::cerr << "    出力[" << index << "]のGetDescに失敗 (HRESULT="
                      << Hex(static_cast<std::uint32_t>(hr)) << ")\n";
            success = false;
            continue;
        }

        std::cout << "    [" << index << "] " << ToUtf8(desc.DeviceName)
                  << " / デスクトップ接続: " << (desc.AttachedToDesktop ? "はい" : "いいえ") << '\n';
        if (desc.AttachedToDesktop)
        {
            const RECT& rect = desc.DesktopCoordinates;
            std::cout << "        デスクトップ領域: " << rect.right - rect.left << " x "
                      << rect.bottom - rect.top << " / 位置: ("
                      << rect.left << ", " << rect.top << ")\n";
        }
    }
}
} // namespace

int main()
{
    const Utf8Console console;
    std::cout << "GPU情報 (C++ / DXGI)\n"
              << "メモリ単位: 1 GiB = 1024 MiB\n"
              << "使用量・予算はこのプロセスの値で、PC全体の使用量ではありません。\n";

    ComPtr<IDXGIFactory1> factory;
    HRESULT hr = CreateDXGIFactory1(IID_PPV_ARGS(factory.GetAddressOf()));
    if (FAILED(hr))
    {
        std::cerr << "CreateDXGIFactory1に失敗 (HRESULT="
                  << Hex(static_cast<std::uint32_t>(hr)) << ")\n";
        return 1;
    }

    UINT hardwareCount = 0;
    UINT softwareCount = 0;
    bool success = true;
    for (UINT index = 0; ; ++index)
    {
        ComPtr<IDXGIAdapter1> adapter;
        hr = factory->EnumAdapters1(index, adapter.GetAddressOf());
        if (hr == DXGI_ERROR_NOT_FOUND)
        {
            break;
        }
        if (FAILED(hr))
        {
            std::cerr << "EnumAdapters1に失敗 (HRESULT="
                      << Hex(static_cast<std::uint32_t>(hr)) << ")\n";
            return 1;
        }

        DXGI_ADAPTER_DESC1 desc{};
        hr = adapter->GetDesc1(&desc);
        if (FAILED(hr))
        {
            std::cerr << "アダプター[" << index << "]のGetDesc1に失敗 (HRESULT="
                      << Hex(static_cast<std::uint32_t>(hr)) << ")\n";
            success = false;
            continue;
        }

        const bool software = (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0;
        if (software)
        {
            ++softwareCount;
        }
        else
        {
            ++hardwareCount;
        }

        std::cout << "\n=== アダプター [" << index << "] ===\n"
                  << "  GPU名                    : " << ToUtf8(desc.Description) << '\n'
                  << "  種類                     : " << (software ? "ソフトウェア" : "ハードウェア") << '\n'
                  << "  ベンダー                 : " << VendorName(desc.VendorId) << '\n'
                  << "  ベンダーID               : " << Hex(desc.VendorId, 4) << '\n'
                  << "  デバイスID               : " << Hex(desc.DeviceId, 4) << '\n'
                  << "  サブシステムID           : " << Hex(desc.SubSysId) << '\n'
                  << "  リビジョン               : " << Hex(desc.Revision, 2) << '\n'
                  << "  LUID (High:Low)          : " << Hex(static_cast<std::uint32_t>(desc.AdapterLuid.HighPart))
                  << ':' << Hex(desc.AdapterLuid.LowPart) << '\n'
                  << "  専用ビデオメモリ (VRAM)  : " << MemorySize(desc.DedicatedVideoMemory) << '\n'
                  << "  専用システムメモリ       : " << MemorySize(desc.DedicatedSystemMemory) << '\n'
                  << "  共有システムメモリ上限   : " << MemorySize(desc.SharedSystemMemory) << '\n';

        PrintProcessMemory(adapter);
        if (!PrintOutputs(adapter.Get()))
        {
            success = false;
        }
    }

    std::cout << "\n取得できたアダプター: ハードウェア " << hardwareCount
              << " / ソフトウェア " << softwareCount << '\n';
    if (hardwareCount + softwareCount == 0)
    {
        std::cerr << "GPU情報を取得できませんでした。\n";
        return 1;
    }
    return success ? 0 : 1;
}
