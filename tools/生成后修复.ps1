# 生成后修复：CubeMX 每次点 GENERATE 都会覆盖两处东西，跑一下这个脚本恢复。
#
#   1) STM32F103XX_FLASH.ld 里的 (READONLY) 关键字
#      它只有 GCC 11+ 才认，本机工具链是 GCC 10.3，留着就报
#      "non constant or forward reference"。
#   2) cmake\stm32cubemx\CMakeLists.txt 的源文件列表
#      它是显式清单，不会自动收集 Core\Src 下新加的 oled.c / servo.c。
#
# 用法：在 PowerShell 里执行
#   pwsh -File tools\生成后修复.ps1
# 或者在工程根目录右键 →「在终端中打开」，然后
#   .\tools\生成后修复.ps1

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$ld   = Join-Path $root "STM32F103XX_FLASH.ld"
$cm   = Join-Path $root "cmake\stm32cubemx\CMakeLists.txt"

# ---------- 1) 链接脚本里的 (READONLY) ----------
$text = [IO.File]::ReadAllText($ld)
$fixed = [regex]::Replace($text, "\(READONLY\)", "")
if ($fixed -ne $text) {
  [IO.File]::WriteAllText($ld, $fixed, (New-Object Text.UTF8Encoding($false)))
  Write-Host "[1/2] 已删除 .ld 里的 (READONLY)"
} else {
  Write-Host "[1/2] .ld 里没有 (READONLY)，跳过"
}

# ---------- 2) CMake 源文件列表 ----------
$cmText = [IO.File]::ReadAllText($cm)
$need = @("oled.c", "servo.c")
$added = @()
foreach ($f in $need) {
  if ($cmText -notmatch [regex]::Escape($f)) {
    $line = "    `${CMAKE_CURRENT_SOURCE_DIR}/../../Core/Src/$f`n"
    $anchor = "    `${CMAKE_CURRENT_SOURCE_DIR}/../../Core/Src/main.c`n"
    if ($cmText -match [regex]::Escape($anchor)) {
      $cmText = $cmText.Replace($anchor, $anchor + $line)
      $added += $f
    } else {
      throw "找不到 main.c 那一行，CMakeLists.txt 结构变了，手动加 $f"
    }
  }
}
if ($added.Count -gt 0) {
  [IO.File]::WriteAllText($cm, $cmText, (New-Object Text.UTF8Encoding($false)))
  Write-Host ("[2/2] 已把 " + ($added -join "、") + " 加进 CMake 源列表")
} else {
  Write-Host "[2/2] CMake 源列表里已有 oled.c / servo.c，跳过"
}

# ---------- 结果自检 ----------
$bad = [regex]::Matches([IO.File]::ReadAllText($ld), "\(READONLY\)").Count
"自检：.ld 里 (READONLY) 剩余 " + $bad + " 处（必须为 0）"
"自检：CMakeLists 里 oled.c=" + ([regex]::Matches([IO.File]::ReadAllText($cm), "oled\.c").Count) +
"  servo.c=" + ([regex]::Matches([IO.File]::ReadAllText($cm), "servo\.c").Count) + "（都应为 1）"
