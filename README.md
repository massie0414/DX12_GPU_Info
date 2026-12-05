# DX12_GPU_Info

C++とDXGIで、このPCのGPU情報を表示する日本語コンソールアプリです。
複数GPUを列挙し、ソフトウェアアダプターが存在する場合も種類を明記して表示します。
プロジェクト名はDX12_GPU_Infoですが、情報の取得にはDXGIを使用し、Direct3D 12デバイスは作成しません。

## 解説記事

実装の説明、ビルド手順、実機での実行結果は、次の記事にまとめています。

[C++とDXGIでPCのGPU情報を表示する｜Visual Studio 2026用ソースコード・ソリューション全文](https://massie0414.com/index.php/game_production/directx/18386/)

## 必要な環境

- Windows 10 / 11（x64）
- Visual Studio 2026
- Visual Studio Installerの「C++によるデスクトップ開発」ワークロード
- MSVC v145のx64/x86ビルドツールとWindows SDK

外部パッケージや旧DirectX SDKは不要です。Windows SDKの`dxgi.lib`をプロジェクトでリンクしています。
Windows SDKバージョンは`10.0`を指定し、インストール済みのSDKを選択します。

## Visual Studioでビルド・実行

1. `DX12_GPU_Info.sln`をVisual Studio 2026で開きます。
2. 構成を`Debug`または`Release`、プラットフォームを`x64`にします。
3. **Ctrl+Shift+B**でビルドします。
4. **Ctrl+F5**（デバッグなしで開始）で実行します。

実行ファイルは`bin\x64\Debug\DX12_GPU_Info.exe`または
`bin\x64\Release\DX12_GPU_Info.exe`に生成されます。
ダブルクリックすると表示後すぐ終了するため、Ctrl+F5またはターミナルから実行してください。

## コマンドラインでビルド・実行

Visual Studio 2026の**Developer PowerShell**を開き、リポジトリのルートで実行します。

```powershell
msbuild .\DX12_GPU_Info.sln /m /p:Configuration=Release /p:Platform=x64
.\bin\x64\Release\DX12_GPU_Info.exe
```

出力はUTF-8です。UTF-8のままファイルに保存する場合は、次のコマンドを使えます。

```powershell
cmd /c ".\bin\x64\Release\DX12_GPU_Info.exe > gpu-info.txt"
```

## 表示内容

- GPU名、ハードウェア／ソフトウェアの区別
- ベンダー名、ベンダーID、デバイスID、サブシステムID、リビジョン、LUID
- 専用ビデオメモリ（VRAM）、専用システムメモリ、共有システムメモリの上限
- このプロセスのローカル／非ローカルメモリの予算と現在使用量
- 各ディスプレイ出力のデバイス名、デスクトップ接続状態、領域と位置

## 値の読み方・エラー処理

- メモリは1024進のGiB / MiBで表示します。共有システムメモリは利用可能な上限で、確保済み容量ではありません。
- `QueryVideoMemoryInfo`の値は**このプログラム自身のプロセス**に対する値です。タスクマネージャーのGPU全体の使用量とは異なり、このアプリでは使用量が0になることもあります。
- プロセス別メモリ情報は各アダプターの**ノード0**について取得します。連結された複数GPUノード全体の合計ではありません。
- ローカル／非ローカルはDXGIのメモリセグメント分類です。内蔵GPUなどでは、ローカルをそのまま専用VRAMと解釈できません。
- 内蔵GPUと外付け・単体GPUの分類、温度、使用率、DirectX 12対応判定は行いません。
- ディスプレイ情報はDXGIが報告するデスクトップ領域で、モニターのネイティブ解像度を表すとは限りません。
- メモリ情報が未対応または取得不可の場合は、HRESULTを表示して他の情報の表示を続けます。
- アダプター／出力の列挙や基本情報の取得に失敗した場合はHRESULTを表示し、終了コード`1`を返します。正常終了は`0`です。

## 構成

```text
DX12_GPU_Info.sln
DX12_GPU_Info/
  DX12_GPU_Info.vcxproj
  DX12_GPU_Info.vcxproj.filters
  main.cpp
```

COMオブジェクトの寿命は`Microsoft::WRL::ComPtr`で管理しています。
アダプター列挙では`DXGI_ERROR_NOT_FOUND`を正常な列挙終了として扱います。

## 参考資料

- [Visual Studio 2026とMSVC v145](https://learn.microsoft.com/en-us/cpp/overview/what-s-new-for-msvc?view=msvc-180)
- [IDXGIFactory1::EnumAdapters1](https://learn.microsoft.com/en-us/windows/win32/api/dxgi/nf-dxgi-idxgifactory1-enumadapters1)
- [DXGI_ADAPTER_DESC1](https://learn.microsoft.com/en-us/windows/win32/api/dxgi/ns-dxgi-dxgi_adapter_desc1)
- [IDXGIAdapter3::QueryVideoMemoryInfo](https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_4/nf-dxgi1_4-idxgiadapter3-queryvideomemoryinfo)
- [DXGI_QUERY_VIDEO_MEMORY_INFO](https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_4/ns-dxgi1_4-dxgi_query_video_memory_info)
