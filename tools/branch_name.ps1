# Writes the release a build's map items come from as a C++ string: "" for
# main's, or the git branch it's made from, as branch-items.yml names it. ""
# for main, a detached checkout, no git, and every build on GitHub Actions,
# a release built from a branch too. The file is rewritten only when it changes.
param([string]$repo, [string]$out)

$branch = ""
if (-not $env:GITHUB_ACTIONS) {
    try { [Console]::OutputEncoding = [Text.Encoding]::UTF8 } catch {}
    try {
        $branch = (& git -C $repo branch --show-current 2>$null | Out-String).Trim()
        if ($LASTEXITCODE -ne 0 -and (Test-Path -LiteralPath (Join-Path $repo ".git"))) {
            Write-Host "branch_name.ps1 : warning : git gave no branch, this build downloads main's map items"
        }
    } catch {}
}
if ($branch -ceq "main") { $branch = "" }

# a run of characters a tag can't have becomes "-", and then 8 characters of the name's
# sha256 tell apart names that came out the same
$name = $branch -creplace '[^A-Za-z0-9._-]+', '-'
if ($name -cne $branch) {
    $sha = [Security.Cryptography.SHA256]::Create().ComputeHash([Text.Encoding]::UTF8.GetBytes($branch))
    $name += "-" + (-join ($sha[0..3] | ForEach-Object { $_.ToString("x2") }))
}

$text = "`"$name`"`n"
$old = if (Test-Path -LiteralPath $out) { [IO.File]::ReadAllText($out) } else { $null }
if ($text -cne $old) {
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $out) | Out-Null
    [IO.File]::WriteAllText($out, $text)
}
