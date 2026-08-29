param(
    [string]$Message = "更新项目",
    [string]$Remote = "origin"
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

function Invoke-Git {
    param(
        [Parameter(Mandatory = $true)]
        [string[]]$GitArguments
    )

    & git @GitArguments
    if ($LASTEXITCODE -ne 0) {
        throw "Git 命令执行失败：git $($GitArguments -join ' ')"
    }
}

$repositoryRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
Push-Location $repositoryRoot

try {
    if (-not (Get-Command git -ErrorAction SilentlyContinue)) {
        throw "未找到 Git，请先安装 Git 并完成 GitHub 登录。"
    }

    $insideWorkTree = & git rev-parse --is-inside-work-tree 2>$null
    if ($LASTEXITCODE -ne 0 -or ($insideWorkTree | Out-String).Trim() -ne "true") {
        throw "脚本所在目录不是 Git 仓库。"
    }

    $branchOutput = & git branch --show-current
    if ($LASTEXITCODE -ne 0) {
        throw "无法读取当前 Git 分支。"
    }

    $currentBranch = ($branchOutput | Out-String).Trim()
    if ([string]::IsNullOrWhiteSpace($currentBranch)) {
        throw "当前处于 detached HEAD 状态，请先切换到需要更新的分支。"
    }

    Write-Host "正在检查并暂存项目改动..."
    Invoke-Git -GitArguments @("add", "-A")
    Invoke-Git -GitArguments @("diff", "--cached", "--check")

    & git diff --cached --quiet
    $diffExitCode = $LASTEXITCODE
    if ($diffExitCode -eq 1) {
        Write-Host "正在提交：$Message"
        Invoke-Git -GitArguments @("commit", "-m", $Message)
    } elseif ($diffExitCode -ne 0) {
        throw "无法检查待提交改动。"
    } else {
        Write-Host "没有新的文件改动，继续检查是否有本地提交需要推送。"
    }

    Write-Host "正在推送到 $Remote/$currentBranch..."
    Invoke-Git -GitArguments @("push", $Remote, $currentBranch)
    Write-Host "GitHub 更新完成。" -ForegroundColor Green
} finally {
    Pop-Location
}
