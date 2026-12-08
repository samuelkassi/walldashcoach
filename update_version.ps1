# Adds 1 to VERSION_BUILD in the given header. Runs before each build.
# With -SetVersion 1.2.0 it instead sets the major, minor and patch numbers
# and resets the build number to 0, for starting work on a new version.
param(
    [Parameter(Mandatory = $true)][string]$HeaderPath,
    [string]$SetVersion
)

$text = [System.IO.File]::ReadAllText((Resolve-Path $HeaderPath))

function Set-Define([string]$source, [string]$name, [int]$value) {
    $match = [regex]::Match($source, "(#define $name )(\d+)")
    if (-not $match.Success) {
        throw "$name not found in $HeaderPath"
    }
    return $source.Remove($match.Index, $match.Length).Insert($match.Index, $match.Groups[1].Value + $value)
}

if ($SetVersion) {
    if ($SetVersion -notmatch '^(\d+)\.(\d+)\.(\d+)$') {
        throw "SetVersion must look like 1.2.0, got '$SetVersion'"
    }
    $text = Set-Define $text 'VERSION_MAJOR' ([int]$Matches[1])
    $text = Set-Define $text 'VERSION_MINOR' ([int]$Matches[2])
    $text = Set-Define $text 'VERSION_PATCH' ([int]$Matches[3])
    $text = Set-Define $text 'VERSION_BUILD' 0
}
else {
    $build = [regex]::Match($text, '#define VERSION_BUILD (\d+)')
    if (-not $build.Success) {
        throw "VERSION_BUILD not found in $HeaderPath"
    }
    $text = Set-Define $text 'VERSION_BUILD' ([int]$build.Groups[1].Value + 1)
}

[System.IO.File]::WriteAllText((Resolve-Path $HeaderPath), $text)
