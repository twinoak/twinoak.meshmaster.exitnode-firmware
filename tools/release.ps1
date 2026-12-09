#Requires -Version 5.1
<#
.SYNOPSIS
    The release, in the parts a workflow runs and a test can run (task p1.11-52).

.DESCRIPTION
    A release of this firmware is one press of *Run workflow* on .github/workflows/release.yml.
    Nothing is typed there, so everything the press has to decide is decided here, in a script
    with a self-test, rather than in shell inside a workflow nobody can run twice:

      check       the rails, on every pull request: VERSION is the one place the version lives,
                  the version it names is NOT one already tagged - which would mean the pull request
                  of the last release is still open - the three manifests that carry the library's
                  version agree with it, CHANGELOG.md's top section is headed with it, and every
                  waiting release note parses.
      plan        what the press is about to do, and the refusals that stop it before anything is
                  built: nothing to release, the version's tag already exists, a ref that is not
                  master. One sentence each.
      notes       the waiting lines, as the bullets of the release's *What's new*, in the order the
                  tasks merged.
      whatsnew    the WHATSNEW.md the step above wrote, held to the shape it is published in:
                  UTF-8 without a byte-order mark, LF, at most 16 384 bytes, every line a bullet
                  or a bullet's continuation, and nothing of Markdown but **bold** and `code`.
                  It stops with the line that broke it, before anything is uploaded.
      boards      the flashing table of the release's notes, from the files that were built: one
                  row a board, with the name a person reads, and beside it the lines that are
                  true of one board and not of the others - a board nobody releasing this
                  firmware has run, and what a board's image links that this repository's MIT
                  licence does not cover.
      move        after the release is out: the lines into release-notes/vX.Y.Z.md as published,
                  release-notes/unreleased/ emptied, the version moved to the next patch in every
                  place that carries it, and CHANGELOG.md's next section opened.
      pr-body     what that pull request says about itself, including why it is a person who
                  merges it: master requires checks, and GitHub holds the ci run of a pull request
                  the job's own token opened for a maintainer's approval.
      outcome     how the step that files them ends. Pushed or not, opened or not, merged or not,
                  in; the exit code and the first line of the run's summary, out. A pull request
                  left OPEN is what every release leaves while master requires a check, so that
                  ending is GREEN and says which pull request a person must merge; a branch that
                  could not be pushed and a pull request that could not be opened are failures and
                  are red.
      ci-commit   which commit the *ci is green* gate must look at. A commit a run of the release
                  workflow puts on master itself gets no ci run - GitHub starts no workflow from an
                  event raised with the job's own token - so the release after it would wait for a
                  run that never comes. This walks master's head back over commits that are the
                  github-actions bot's AND touch nothing but the release's own files, and names the
                  commit ci really ran on.

    The version is in VERSION at the root, as one line, and it names the release that comes NEXT.
    That is what lets the whole thing be one press: the workflow reads the number instead of being
    told it, and the pull request after a release moves it on. A bigger step than a patch is one
    line edited beforehand, in a pull request of its own.

    docs/release.md is the page. tasks/RUNBOOK.md is where a task is told to leave its line.

.PARAMETER Action
    check, plan, notes, whatsnew, boards, move, pr-body, outcome or ci-commit. See above.

.PARAMETER Repository
    The working tree to act in. The repository root by default.

.PARAMETER Ref
    plan: the ref the press named, empty for the workflow's own. Only a dry run may name one that
    is not master.

.PARAMETER Sha
    move: the commit the release was made from, for the stamp of the archived notes.
    ci-commit: where to start walking. HEAD by default.

.PARAMETER Out
    notes, pr-body: the file to write to. Standard output as well, either way.

.PARAMETER File
    whatsnew: the WHATSNEW.md to hold to its shape - the file the notes' step wrote, as it will
    be uploaded.

.PARAMETER Dir
    boards: where the release's .bin files are. The table is built from the files that are there,
    so a board whose build did not arrive is in no row.

.PARAMETER Tag
    pr-body, outcome: the tag of the release that was just published. It is passed in rather than
    read, because by then the move has already put the NEXT version in VERSION.
    boards: the vX.Y.Z in the published files' names, which for a dry run is v0.0.0-dryrun and not
    the tag `plan` named.

.PARAMETER Branch
    outcome: the branch the notes' commit was pushed to, release/vX.Y.Z.

.PARAMETER Number
    outcome: the pull request, once there is one.

.PARAMETER Pushed
.PARAMETER Opened
.PARAMETER Merged
    outcome: how far the step got.

.PARAMETER Because
    outcome: what failed, in the step's own words, where it knows better than the state does - the
    move itself failing is the one case. The sentence of the state otherwise.

.PARAMETER DryRun
    plan: a rehearsal. The version is 0.0.0-dryrun+<sha7>, nothing is refused, and what a real
    release WOULD refuse is printed as a warning so that the rehearsal rehearses that too.

.PARAMETER At
    The moment to stamp the archived notes with. Now, unless a caller (the self-test) pins it.

.PARAMETER SelfTest
    Build a scratch repository in a temporary directory and run every case above against it. CI
    runs this, like tools/check-runners.py --self-test and its cousins.

.OUTPUTS
    Lines for the run's log. The machine-readable ones are `key=value`, and are appended to
    $env:GITHUB_OUTPUT when a workflow set it.
#>
[CmdletBinding()]
param(
    [ValidateSet('check', 'plan', 'notes', 'whatsnew', 'boards', 'move', 'pr-body', 'outcome', 'ci-commit')]
    [string]$Action = '',
    [string]$Repository = '',
    [string]$Ref = '',
    [string]$Sha = '',
    [string]$Out = '',
    [string]$File = '',
    [string]$Dir = '',
    [string]$Tag = '',
    [string]$Branch = '',
    [string]$Number = '',
    [string]$Because = '',
    [switch]$Pushed,
    [switch]$Opened,
    [switch]$Merged,
    [switch]$DryRun,
    [datetime]$At = [datetime]::UtcNow,
    [switch]$SelfTest
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

# A release note is a sentence or two about what a person who runs an exit node will notice. The
# bound is generous where meshmaster.dk's is 120 characters, because that repository's notes are
# shown as a list on a page and these are read inside a GitHub release beside the flashing table.
$script:MaxNoteLength = 400

# WHATSNEW.md is those same lines as a FILE of the release, beside manifest.json, so that an owner
# reads what an update brings where the update is offered instead of on GitHub: meshmaster.dk keeps
# it with the release it imports and draws it (its task p4.49-262, task p1.22-73 here). It is NOT
# in the manifest and NOT signed - text about a release is never a part of what a board trusts.
#
# Both repositories hold it to the same shape, and this is its bound. The file is read by a drawer
# that knows `**bold**` and a `code span` and shows everything else as the characters it is made
# of, so a link, a table or a tag in a line would be read there as its punctuation - which is why
# a release whose notes carry any of it stops with the line that broke it.
$script:MaxWhatsNewBytes = 16384

# What the pull request after a release is allowed to touch, and nothing else (deliverable 6).
# ci-commit will only walk back over a commit whose every file is one of these.
$script:ReleaseOwnFiles = @(
    'VERSION',
    'CHANGELOG.md',
    'lib/agent-core/library.json',
    'lib/agent-core/idf_component.yml',
    'lib/agent-core/include/agent/Version.h'
)
$script:ReleaseOwnPrefixes = @('release-notes/')

# What master requires before a merge, which is why the pull request after a release is a person's
# to merge and not the job's: the job's own token cannot wait for these. GitHub does start a `ci`
# run for that pull request and then holds it for a maintainer's approval, so neither check reports
# until somebody approves it. It is a repository setting - Settings > Branches - and this is the
# only copy of it in the tree: the sentence a release ends with and the pull request's own body
# both read it from here. Taking the checks off master is what would let the job merge its own
# pull request (pile 1.12's FOLLOWUPS.md, Thomas's to decide).
$script:MasterRequires = @('build (heltec_v3)', 'native tests')

# ---- the boards a release publishes -------------------------------------------------------------

# EVERY BOARD THE RELEASE PUBLISHES, in release.yml's matrix order, and the name a PERSON reads in
# the notes' flashing table. The environment names are tools/release/build_release.py's `BOARDS`
# and the two workflows' matrices; the LABELS are here and nowhere else, which is why `boards`
# below builds that table rather than a `case` in release.yml's shell. A file in the release for a
# board that is not here stops the run before anything is published: a release must not offer a
# file under a name nobody chose. The self-test holds this list against `BOARDS`.
$script:BoardLabels = [ordered]@{
    'heltec_v3'    = 'Heltec V3'
    'heltec_v4'    = 'Heltec V4'
    'thinknode_m7' = 'ThinkNode M7'
}

# BOARDS NOBODY WHO RELEASES THIS FIRMWARE HAS RUN (task p1.28-84). Each board named here gets one
# line of its own in the release's notes saying so, beside the flashing table, for as long as it is
# named. **Taking a board off this list is deleting one line of it**, and that follows a person's
# log from the bench - docs/field.md's sheet is the walk and the phase's FOLLOWUPS.md is where its
# lines land. An empty list is the ordinary state of this repository and prints nothing.
$script:BoardsNobodyHasRun = @('thinknode_m7')

# The line each of them gets, with the board's label. One line, on the release's page, where a
# person chooses a file - not in WHATSNEW.md, which is this release's own news and not a standing
# fact about a board.
$script:BoardNotRunLine = '- **Nobody who releases this firmware has run a {0}.** Its image is built here and its tests are the same tests, and no line of that board''s own serial console has been read back: what it does on its radio, its LEDs, its memory and its network port is unverified. The first person to flash one is the first to see it run, and `docs/field.md` in the repository is the walk to read it off - whose lines are what takes this line away again.'

# WHAT A BOARD'S IMAGE LINKS that this repository's MIT licence does not cover, by board, for the
# files of that board and of no other. A person who is handed a `.bin` is told in the notes of the
# release they got it from. README.md's *Licence* is the whole of it; this is the short form.
$script:BoardLinks = [ordered]@{
    'thinknode_m7' = '- **The {0}''s two files link a copyleft library.** They statically link `liamcottle/ESP32-CH390` at commit `47b401f1de546118b03c18b5689dedec45871f2d`, the driver for that board''s CH390 Ethernet chip, which is **LGPL-3.0-or-later**; no other board''s files hold a byte of it. What that licence asks is that the library can be replaced in the image, and this repository at this tag is that: the pin and every flag the image is built with are in `platformio.ini`, the two source files that use it are `src/net/EthLink.h` and `src/net/EthLink.cpp`, and `README.md`''s *Licence* says the rest.'
}

# The identity the workflow commits as. ci-commit insists on it: a commit touching only the files
# above, made by anybody else, is a commit ci did run on and must be waited for.
$script:BotEmail = '41898282+github-actions[bot]@users.noreply.github.com'
$script:BotName = 'github-actions[bot]'

# ---- the pieces ---------------------------------------------------------------------------------

function Resolve-Root {
    param([string]$Path)

    if (-not $Path) { $Path = Join-Path $PSScriptRoot '..' }
    return (Resolve-Path -LiteralPath $Path).Path
}

function Read-Text {
    param([string]$Path)

    return ([System.IO.File]::ReadAllText($Path) -replace "`r`n", "`n")
}

function Write-Text {
    param([string]$Path, [string]$Content)

    [System.IO.File]::WriteAllText($Path, ($Content -replace "`r`n", "`n"))
}

function Invoke-Git {
    param([string]$Root, [string[]]$Arguments)

    # Windows PowerShell wraps a native command's stderr in an ErrorRecord when it is redirected,
    # and $ErrorActionPreference = 'Stop' then turns git's every warning into a terminating error.
    # Local to this function, so that a real failure of the script still stops it.
    $ErrorActionPreference = 'Continue'
    $output = & git -C $Root @Arguments 2>$null
    # `$null | ForEach-Object` runs the body ONCE in Windows PowerShell, so a git command that
    # printed nothing would come back as one empty line rather than as nothing. Hence the foreach.
    # The answer unrolls on the way out, as every PowerShell function's does, so EVERY caller here
    # wraps the call in @() before asking it for .Count or an element.
    $lines = @()
    foreach ($line in @($output)) { if ($null -ne $line) { $lines += "$line" } }
    return $lines
}

function Get-DeclaredVersion {
    param([string]$Root)

    $file = Join-Path $Root 'VERSION'
    if (-not (Test-Path -LiteralPath $file)) {
        throw "There is no VERSION at the root of $Root; it is the one place the version lives (docs/release.md)."
    }
    $value = (Read-Text $file).Trim()
    if ($value -notmatch '^\d+\.\d+\.\d+$') {
        throw "VERSION says '$value'; it holds one line, X.Y.Z, and it names the release that comes next."
    }
    return $value
}

function Get-NextPatch {
    param([string]$Version)

    $parts = $Version -split '\.'
    return "$($parts[0]).$($parts[1]).$([int]$parts[2] + 1)"
}

# Is this tag published? Asked of the tags git knows HERE, which is why the two workflows that ask
# fetch them first: a checkout that fetched none knows none and would answer no to everything
# (.github/workflows/ci.yml's native job, release.yml's plan job).
function Test-TagExists {
    param([string]$Root, [string]$Tag)

    return (@(Invoke-Git $Root @('tag', '--list', $Tag)).Count -gt 0)
}

# The three manifests that carry the library's version, each with the one line that carries it.
# The pattern is the whole line, so a version inside a comment or a dependency's pin is not it.
function Get-VersionCarriers {
    param([string]$Root)

    return @(
        [ordered]@{
            path    = 'lib/agent-core/include/agent/Version.h'
            pattern = '(?m)^(#define AGENT_CORE_VERSION ")(\d+\.\d+\.\d+)(")$'
        },
        [ordered]@{
            path    = 'lib/agent-core/library.json'
            pattern = '(?m)^(\s*"version": ")(\d+\.\d+\.\d+)(",)$'
        },
        [ordered]@{
            path    = 'lib/agent-core/idf_component.yml'
            pattern = '(?m)^(version: ")(\d+\.\d+\.\d+)(")$'
        }
    )
}

function Get-CarriedVersion {
    param([string]$Root, $Carrier)

    $file = Join-Path $Root $Carrier.path
    if (-not (Test-Path -LiteralPath $file)) { throw "no $($Carrier.path)" }
    $text = Read-Text $file
    $found = [regex]::Matches($text, $Carrier.pattern)
    if ($found.Count -ne 1) {
        throw "$($Carrier.path) states the library's version on $($found.Count) line(s); exactly one is expected."
    }
    return $found[0].Groups[2].Value
}

function Set-CarriedVersion {
    param([string]$Root, $Carrier, [string]$Version)

    $file = Join-Path $Root $Carrier.path
    $text = Read-Text $file
    $replaced = [regex]::Replace($text, $Carrier.pattern, "`${1}$Version`${3}")
    Write-Text $file $replaced
}

# CHANGELOG.md's top section is headed with the version the repository names, so the file reads
# right AT THE TAG for a consumer that pins it: at v0.7.1 the first heading says v0.7.1, where it
# used to say "Unreleased". The Walter's upstream watch takes exactly that first section
# (twinoak.meshcore.walter-firmware, .github/workflows/upstream.yml: `git show <tag>:CHANGELOG.md |
# sed -n "/^## /,/^## /p"`), so this is what keeps that quotation honest.
function Get-ChangelogTop {
    param([string]$Root)

    $file = Join-Path $Root 'CHANGELOG.md'
    if (-not (Test-Path -LiteralPath $file)) { throw 'no CHANGELOG.md' }
    foreach ($line in (Read-Text $file) -split "`n") {
        if ($line -match '^## v(\d+\.\d+\.\d+)( |$)') { return $Matches[1] }
        if ($line -match '^## ') {
            throw ("CHANGELOG.md's first section is '$line'; " + 'the top section is headed with the version the repository names, as "## vX.Y.Z" or "## vX.Y.Z - a title" (docs/release.md).')
        }
    }
    throw 'CHANGELOG.md has no `## vX.Y.Z` section.'
}

function Open-ChangelogSection {
    param([string]$Root, [string]$Version)

    $file = Join-Path $Root 'CHANGELOG.md'
    $lines = @((Read-Text $file) -split "`n")
    for ($i = 0; $i -lt $lines.Count; $i++) {
        if ($lines[$i] -match '^## v\d+\.\d+\.\d+( |$)') {
            $before = @()
            if ($i -gt 0) { $before = @($lines[0..($i - 1)]) }
            $opened = $before + @("## v$Version", '', 'Nothing yet.', '') + @($lines[$i..($lines.Count - 1)])
            Write-Text $file ($opened -join "`n")
            return
        }
    }
    throw 'CHANGELOG.md has no `## vX.Y.Z` section to open the next one above.'
}

function Get-UnreleasedDirectory {
    param([string]$Root)

    return (Join-Path $Root 'release-notes/unreleased')
}

# The waiting lines, in the order the tasks MERGED: the commit that added each file, read along
# master's first parent so that a `--no-ff` merge of a task branch is the commit, and its date is
# the moment that task landed. A file git does not know yet - a line written in the working tree,
# which is every line while its own pull request is open - sorts last, by name.
function Get-Notes {
    param([string]$Root)

    $directory = Get-UnreleasedDirectory $Root
    if (-not (Test-Path -LiteralPath $directory)) { return @() }

    $notes = @()
    foreach ($file in @(Get-ChildItem -LiteralPath $directory -Filter '*.md' -File | Sort-Object -Property Name)) {
        $relative = "release-notes/unreleased/$($file.Name)"
        $stamp = [long]::MaxValue
        $merged = @(Invoke-Git $Root @('log', '--first-parent', '--diff-filter=A', '--format=%ct', '-1', '--', $relative))
        if ($merged.Count -gt 0 -and $merged[0] -match '^\d+$') { $stamp = [long]$merged[0] }
        $notes += [ordered]@{
            name   = $file.Name
            path   = $relative
            text   = Read-Note -Path $file.FullName -Relative $relative
            merged = $stamp
        }
    }

    return @($notes | Sort-Object -Property @{ Expression = { $_.merged } }, @{ Expression = { $_.name } })
}

# One paragraph, plain words, about what a person who runs an exit node will notice. No heading, no
# list marker, no blank line: the release renders it as one bullet and nothing else.
function Read-Note {
    param([string]$Path, [string]$Relative)

    $lines = @((Read-Text $Path) -split "`n")
    while ($lines.Count -gt 0 -and $lines[0].Trim().Length -eq 0) { $lines = @($lines[1..($lines.Count - 1)]) }
    while ($lines.Count -gt 0 -and $lines[-1].Trim().Length -eq 0) { $lines = @($lines[0..($lines.Count - 2)]) }

    if ($lines.Count -eq 0) { throw "$Relative is empty; a release note is one or two sentences about what a person will notice (docs/release.md)." }

    foreach ($line in $lines) {
        if ($line.Trim().Length -eq 0) { throw "$Relative has a blank line in it; a release note is one paragraph (docs/release.md)." }
        if ($line -match '^\s*(#|[-*+] |\||>)') { throw "$Relative begins a line with '$($line.Trim())'; a release note carries no heading, no list marker and no quote - the release makes the bullet (docs/release.md)." }
    }

    $text = (($lines | ForEach-Object { $_.Trim() }) -join ' ').Trim()
    if ($text.Length -gt $script:MaxNoteLength) {
        throw "$Relative is $($text.Length) characters; the bound is $script:MaxNoteLength (docs/release.md)."
    }
    return $text
}

function Format-Bullets {
    param($Notes)

    return (@($Notes | ForEach-Object { "- $($_.text)" }) -join "`n")
}

# What of Markdown a bullet of WHATSNEW.md may carry, in one place: `**bold**` and a `code span`.
# Code spans come out first, because anything at all is literal inside one - heltec_v3's
# underscore, a console line, a path - and then bold, and what is left has to be prose. Empty when
# the line is clean, and the name of what it carries otherwise.
function Find-WhatsNewMarkup {
    param([string]$Line)

    $prose = [regex]::Replace($Line, '`[^`]*`', ' ')
    if ($prose.Contains('`')) { return 'a code span that is never closed' }
    $prose = [regex]::Replace($prose, '\*\*[^*]+\*\*', ' ')
    if ($prose.Contains('*')) { return 'an asterisk that is not part of **bold**' }

    # Two characters first, so that a link is called a link rather than a bracket.
    foreach ($markup in @(
            @('](', 'a link'),
            @('~~', 'strikethrough'),
            @('[', 'a bracket, which Markdown reads as a link'),
            @(']', 'a bracket, which Markdown reads as a link'),
            @('<', 'a tag, which Markdown reads as HTML or as an address'),
            @('>', 'a tag, which Markdown reads as HTML, an address or a quote'),
            @('|', 'a pipe, which Markdown reads as a table'),
            @('_', 'an underscore, which Markdown reads as emphasis')
        )) {
        if ($prose.Contains($markup[0])) { return $markup[1] }
    }
    return ''
}

# The shape of WHATSNEW.md, held over the text that is about to be written or uploaded. It throws
# with the line that broke it: the sentence is what a person reading a stopped release has.
function Test-WhatsNew {
    param([string]$Text)

    $bytes = [System.Text.Encoding]::UTF8.GetByteCount($Text)
    if ($bytes -gt $script:MaxWhatsNewBytes) {
        throw "WHATSNEW.md is $bytes bytes; the bound is $script:MaxWhatsNewBytes (docs/release.md)."
    }
    if ($Text.Contains("`r")) {
        throw 'WHATSNEW.md carries a carriage return; the file is UTF-8 and LF (docs/release.md).'
    }

    $lines = @($Text -split "`n")
    # The file ends with one newline, so the last piece of the split is empty and is not a line.
    if ($lines.Count -gt 0 -and $lines[-1].Length -eq 0) {
        if ($lines.Count -eq 1) { $lines = @() } else { $lines = @($lines[0..($lines.Count - 2)]) }
    }

    foreach ($line in $lines) {
        if ($line -notmatch '^- \S' -and $line -notmatch '^  \S') {
            throw "WHATSNEW.md has a line that is neither a bullet nor a bullet's continuation: '$line' (docs/release.md)."
        }
        $markup = Find-WhatsNewMarkup $line
        if ($markup) {
            throw "WHATSNEW.md carries $markup, where a bullet holds no Markdown but **bold** and ``code``: '$line' (docs/release.md)."
        }
    }
}

# Read it as the drawer at the other end will: the bytes, UTF-8 and strictly, with no byte-order
# mark in front of them and with the line endings left exactly as they are. Read-Text would have
# turned a CRLF file into an LF one and hidden the one thing this is here to see.
function Read-WhatsNew {
    param([string]$Path)

    if (-not (Test-Path -LiteralPath $Path)) {
        throw "There is no WHATSNEW.md at $Path; the notes' step writes it (docs/release.md)."
    }
    $bytes = [System.IO.File]::ReadAllBytes($Path)
    if ($bytes.Length -ge 3 -and $bytes[0] -eq 0xEF -and $bytes[1] -eq 0xBB -and $bytes[2] -eq 0xBF) {
        throw 'WHATSNEW.md begins with a byte-order mark; the file is UTF-8 without one (docs/release.md).'
    }
    $strict = New-Object System.Text.UTF8Encoding($false, $true)
    try { return $strict.GetString($bytes) }
    catch { throw 'WHATSNEW.md is not UTF-8 (docs/release.md).' }
}

function Write-Pair {
    param([string]$Key, [string]$Value)

    Write-Output "$Key=$Value"
    if ($env:GITHUB_OUTPUT) { Add-Content -LiteralPath $env:GITHUB_OUTPUT -Value "$Key=$Value" }
}

# ---- check ---------------------------------------------------------------------------------------

function Invoke-Check {
    param([string]$Root, [switch]$Quiet, [switch]$NoTagProbe)

    $version = Get-DeclaredVersion $Root

    # VERSION names the release that comes NEXT, so a version whose tag is already published means
    # the pull request that release opened has not landed yet - and every task that merges
    # meanwhile files its notes under a version that is already out, which is what happened to
    # piles 1.24 and 1.25 after v0.7.8 (task p1.26-79). It is the FIRST thing checked, because
    # nothing else here can see it: the three manifests and the changelog all agree with a VERSION
    # that is simply the wrong number, so every rail below is green.
    if (-not $NoTagProbe -and (Test-TagExists -Root $Root -Tag "v$version")) {
        throw ("VERSION says $version and v$version is already tagged, so the pull request the release of v$version " +
            "opened - VERSION and the three manifests to $(Get-NextPatch $version), CHANGELOG.md's next section - " +
            'has to be merged before this one (docs/release.md, section 6).')
    }

    $wrong = @()

    foreach ($carrier in Get-VersionCarriers $Root) {
        $carried = Get-CarriedVersion -Root $Root -Carrier $carrier
        if ($carried -ne $version) {
            $wrong += "$($carrier.path) says $carried where VERSION says $version."
        }
        else {
            Write-Output "$($carrier.path) -> $carried"
        }
    }

    $top = Get-ChangelogTop $Root
    if ($top -ne $version) {
        $wrong += "CHANGELOG.md's top section is headed v$top where VERSION says $version."
    }
    else {
        Write-Output "CHANGELOG.md -> v$top"
    }

    $gitkeep = Join-Path (Get-UnreleasedDirectory $Root) '.gitkeep'
    if (-not (Test-Path -LiteralPath $gitkeep)) {
        $wrong += 'release-notes/unreleased/.gitkeep is gone; it is what keeps the directory through a release that empties it.'
    }

    $notes = @(Get-Notes $Root)
    foreach ($note in $notes) { Write-Output "$($note.path) -> $($note.text.Length) characters" }

    if ($wrong.Count -gt 0) {
        throw ("The version is in one place, VERSION, and these do not agree with it:`n  " + ($wrong -join "`n  ") + "`nMove them together, or let the release's own pull request do it (docs/release.md).")
    }

    # The waiting lines also have to compile into a WHATSNEW.md of the shape the release publishes
    # it in, so that a line no release could carry is a red check on its own pull request and not a
    # surprise during a release (docs/release.md, section 2).
    if ($notes.Count -gt 0) { Test-WhatsNew ((Format-Bullets $notes) + "`n") }

    Write-Output "The release rails hold: VERSION $version, $($notes.Count) line(s) waiting."
    if (-not $Quiet) {
        Write-Pair 'version' $version
        Write-Pair 'lines' "$($notes.Count)"
    }
}

# ---- plan ----------------------------------------------------------------------------------------

function Invoke-Plan {
    param([string]$Root, [string]$Ref, [bool]$IsDryRun)

    $version = Get-DeclaredVersion $Root
    $tag = "v$version"
    $head = @(Invoke-Git $Root @('rev-parse', 'HEAD'))[0]
    $short = $head.Substring(0, 7)

    $refusals = @()

    # From master's head and no other commit. `ref` is what the press named; empty is the
    # workflow's own ref, which is master.
    $named = $Ref.Trim()
    if ($named -and $named -ne 'master' -and $named -ne 'refs/heads/master') {
        $refusals += "A release is made from master and from nothing else, and '$named' is not master - only a dry run may name another ref."
    }
    else {
        $masterHead = @(Invoke-Git $Root @('rev-parse', 'refs/remotes/origin/master'))
        if ($masterHead.Count -gt 0 -and $masterHead[0] -match '^[0-9a-f]{40}$' -and $masterHead[0] -ne $head) {
            $refusals += "A release is made from master's head, and $short is not it ($($masterHead[0].Substring(0, 7)) is) - pull and press again."
        }
    }

    $notes = @(Get-Notes $Root)
    if ($notes.Count -eq 0) {
        $refusals += 'There is nothing to release: no task has left a line in release-notes/unreleased/ since the last release.'
    }

    if (Test-TagExists -Root $Root -Tag $tag) {
        $refusals += "The tag $tag already exists, so the version was not moved on after the last release: merge the open release pull request, or move VERSION and the three manifests to $(Get-NextPatch $version) by hand, and press again."
    }

    # The rails of `check` are a refusal too: a release must not publish a version the manifests
    # inside the image disagree with. Without the tag probe: the refusal above is that same fact in
    # a press's own words - *move VERSION on, or merge the pull request* - and a press reads one
    # sentence about it and not two.
    try { Invoke-Check -Root $Root -Quiet -NoTagProbe | Out-Null }
    catch {
        $first = @($_.Exception.Message -split "`n")[0]
        $refusals += $first
    }

    if ($IsDryRun) {
        $full = "0.0.0-dryrun+$short"
        Write-Pair 'release' 'false'
    }
    else {
        $full = "$version+$short"
        Write-Pair 'release' 'true'
    }

    Write-Pair 'sha' $head
    Write-Pair 'version' $version
    Write-Pair 'tag' $tag
    Write-Pair 'full' $full
    Write-Pair 'lines' "$($notes.Count)"
    Write-Pair 'refusals' "$($refusals.Count)"

    foreach ($refusal in $refusals) {
        if ($IsDryRun) { Write-Output "would refuse a release: $refusal" }
        else { Write-Output "refused: $refusal" }
    }

    if ($refusals.Count -gt 0 -and -not $IsDryRun) { throw $refusals[0] }

    if ($IsDryRun) { Write-Output "Dry run of $tag from $short as $full; nothing will be published." }
    else { Write-Output "Releasing $tag from $short as $full, with $($notes.Count) line(s)." }
}

# ---- notes ---------------------------------------------------------------------------------------

function Invoke-Notes {
    param([string]$Root, [string]$Out)

    $notes = @(Get-Notes $Root)
    if ($notes.Count -eq 0) { throw 'There is nothing to release: no line is waiting in release-notes/unreleased/.' }

    $bullets = Format-Bullets $notes
    # Held to the shape of WHATSNEW.md BEFORE the file is written, so that a release stops here,
    # with the line that broke it, rather than publishing notes the other end cannot draw.
    Test-WhatsNew ($bullets + "`n")
    if ($Out) {
        # .NET's current directory is not PowerShell's, and Write-Text is [System.IO.File]'s.
        if (-not [System.IO.Path]::IsPathRooted($Out)) { $Out = Join-Path (Get-Location).Path $Out }
        Write-Text $Out ($bullets + "`n")
    }
    Write-Output $bullets
    Write-Pair 'lines' "$($notes.Count)"
}

# ---- whatsnew ------------------------------------------------------------------------------------

function Invoke-WhatsNew {
    param([string]$File)

    if (-not $File) { throw 'Name the file with -File: the WHATSNEW.md the notes'' step wrote.' }
    if (-not [System.IO.Path]::IsPathRooted($File)) { $File = Join-Path (Get-Location).Path $File }

    $text = Read-WhatsNew $File
    Test-WhatsNew $text
    $lines = @(($text -split "`n") | Where-Object { $_.Length -gt 0 })
    Write-Output $text.TrimEnd("`n")
    Write-Output "WHATSNEW.md holds its shape: $($lines.Count) line(s), $([System.Text.Encoding]::UTF8.GetByteCount($text)) of at most $script:MaxWhatsNewBytes bytes."
}

# ---- boards --------------------------------------------------------------------------------------

# The flashing table of the release's notes, and the lines that are one board's own. Built from
# the files that are in the release - so the table names what was really built and uploaded - with
# the label of each board, and the per-board lines of the two lists above after it. release.yml
# writes it beside the release and `cat`s it into NOTES.md.
function Invoke-Boards {
    param([string]$Dir, [string]$Tag, [string]$Out)

    if (-not $Dir) { throw 'Name the directory with -Dir: where the release''s .bin files are.' }
    if (-not $Tag) { throw 'Name the tag with -Tag: the vX.Y.Z in the published files'' names.' }
    if (-not [System.IO.Path]::IsPathRooted($Dir)) { $Dir = Join-Path (Get-Location).Path $Dir }
    if (-not (Test-Path -LiteralPath $Dir)) { throw "There is no ${Dir}: the release's files go there." }

    $suffix = "-$Tag-merged.bin"
    $prefix = 'meshmaster-agent-'
    $found = @()
    foreach ($file in @(Get-ChildItem -LiteralPath $Dir -Filter "$prefix*$suffix" -File | Sort-Object Name)) {
        $board = $file.Name.Substring($prefix.Length, $file.Name.Length - $prefix.Length - $suffix.Length)
        if (-not $script:BoardLabels.Contains($board)) {
            throw "The release carries $($file.Name) and tools/release.ps1 has no name for the board '$board': add it to `$script:BoardLabels, beside build_release.py's BOARDS and both workflows' matrices. A release does not offer a file under a name nobody chose."
        }
        $found += $board
    }
    if ($found.Count -eq 0) {
        throw "There is no $prefix<board>$suffix in ${Dir}: the build left nothing to make a flashing table of."
    }

    # The list's order, which is the matrix's, and not the order a directory listing came back in.
    $boards = @($script:BoardLabels.Keys | Where-Object { $found -contains $_ })

    $lines = @()
    $lines += '| Board | First install: a new board, or one running other firmware | Upgrade: a board already running this firmware |'
    $lines += '|---|---|---|'
    foreach ($board in $boards) {
        $lines += ('| {0} | `{1}{2}-{3}-merged.bin` | `{1}{2}-{3}.bin` |' -f $script:BoardLabels[$board], $prefix, $board, $Tag)
    }
    foreach ($board in $boards) {
        if ($script:BoardsNobodyHasRun -contains $board) {
            $lines += ''
            $lines += ($script:BoardNotRunLine -f $script:BoardLabels[$board])
        }
    }
    foreach ($board in $boards) {
        if ($script:BoardLinks.Contains($board)) {
            $lines += ''
            $lines += ($script:BoardLinks[$board] -f $script:BoardLabels[$board])
        }
    }

    $text = ($lines -join "`n") + "`n"
    if ($Out) {
        if (-not [System.IO.Path]::IsPathRooted($Out)) { $Out = Join-Path (Get-Location).Path $Out }
        Write-Text $Out $text
    }
    Write-Output $text.TrimEnd("`n")
    Write-Pair 'boards' ($boards -join ',')
}

# ---- move ----------------------------------------------------------------------------------------

function Invoke-Move {
    param([string]$Root, [string]$Sha, [datetime]$At)

    $version = Get-DeclaredVersion $Root
    $notes = @(Get-Notes $Root)
    if ($notes.Count -eq 0) { throw "There is nothing to move: release-notes/unreleased/ is empty, so v$version published no line." }

    $bullets = Format-Bullets $notes
    $stamp = $At.ToUniversalTime().ToString('yyyy-MM-dd HH:mm')
    $from = 'an unnamed commit'
    if ($Sha) { $from = "``$($Sha.Substring(0, [Math]::Min(7, $Sha.Length)))``" }

    $archive = "release-notes/v$version.md"
    $published = @"
# v$version

Released $stamp UTC from $from. These are the bullets of that release's *What's new*, as published.

$bullets
"@
    Write-Text (Join-Path $Root $archive) ($published + "`n")

    foreach ($note in $notes) { Remove-Item -LiteralPath (Join-Path $Root $note.path) -Force }

    $next = Get-NextPatch $version
    Write-Text (Join-Path $Root 'VERSION') "$next`n"
    foreach ($carrier in Get-VersionCarriers $Root) { Set-CarriedVersion -Root $Root -Carrier $carrier -Version $next }
    Open-ChangelogSection -Root $Root -Version $next

    Write-Output "v${version}: $($notes.Count) line(s) into $archive, release-notes/unreleased/ emptied, the version moved to $next."
    Write-Pair 'moved' "$($notes.Count)"
    Write-Pair 'archive' $archive
    Write-Pair 'next' $next
}

# ---- the pull request a release leaves behind ----------------------------------------------------

function Format-RequiredChecks {
    return (@($script:MasterRequires | ForEach-Object { "``$_``" }) -join ' and ')
}

# What that pull request says about itself. The last half is the part that matters to whoever opens
# it: master requires checks, GitHub holds this pull request's own ci run for a maintainer's
# approval, and either way of finishing is right (task p1.12-54). It used to say that no check runs
# on it at all, which is not what happens.
function Get-NotesPullRequestBody {
    param([string]$Tag)

    $requires = Format-RequiredChecks
    return (@(
        "**$Tag is published.** This is what a release leaves behind, and the workflow that published it opened this (``.github/workflows/release.yml``, docs/release.md):",
        '',
        "- the lines that release shipped, out of ``release-notes/unreleased/`` and into ``release-notes/$Tag.md``, as published;",
        '- the version moved to the next patch in the four places that carry it: `VERSION`, `lib/agent-core/include/agent/Version.h`, `lib/agent-core/library.json` and `lib/agent-core/idf_component.yml`;',
        "- ``CHANGELOG.md``'s next section opened above the released one, so the file reads right at ``$Tag`` for a consumer that pins it.",
        '',
        "**A person merges this one.** ``master`` requires $requires before a merge, and the job that opened this cannot wait for them: GitHub does start a ``ci`` run for a pull request raised with the job's own token, but holds it for a maintainer's approval (*1 workflow awaiting approval*), so until somebody approves it neither check reports - and a run left unapproved ends as a failure.",
        '',
        'Either way of finishing is right:',
        '',
        '- **approve the run** on this pull request and merge it when it is green;',
        "- **merge it without waiting.** The commit touches the release's own files and nothing else, which is also what lets the next release read ``ci``'s verdict from the commit underneath this one.",
        '',
        'Until this lands, the next press refuses: the tag of the version it would release already exists.'
    ) -join "`n")
}

# How the step that files the notes ends, in ONE place (task p1.12-54, deliverable 2): pushed or
# not, opened or not, merged or not, in; the exit code, the first line of the run's summary and the
# sentence the step ends with, out.
#
# The ending that is not a failure is the one every release of this repository has: the pull request
# is open, master requires checks on it, and the job cannot wait for them. A release that published
# is a GREEN run whose summary's first line names the pull request a person must merge - the Walter
# firmware's release.yml ends the same way (its `waiting`). Red is kept for the two endings where
# nothing is waiting for anybody because something failed: the branch never reached origin, or the
# pull request was not opened.
function Get-NotesPullRequestOutcome {
    param(
        [string]$Tag,
        [string]$Branch,
        [string]$Number,
        [bool]$Pushed,
        [bool]$Opened,
        [bool]$Merged,
        [string]$Because
    )

    $refuses = "Until then the next press refuses with *the tag $Tag already exists* - which is the point: the version has not moved (docs/release.md)."

    if ($Merged) {
        return [pscustomobject]@{
            code  = 0
            why   = ''
            lines = @("$Tag's notes and version went to master as pull request #$Number, squashed from ``$Branch``.")
        }
    }

    if ($Opened) {
        $requires = Format-RequiredChecks
        return [pscustomobject]@{
            code  = 0
            why   = "$Tag is published; pull request #$Number files its notes and moves the version on, and is left for a person to merge"
            lines = @(
                "### $Tag is published; pull request #$Number is left for a person to merge",
                '',
                "The release is out and nothing needs undoing. What is left is the pull request that files its notes and moves the version on: #$Number, from ``$Branch``. This job cannot merge it, and that is every release - ``master`` requires $requires before a merge, and GitHub holds the ``ci`` run of a pull request raised with the job's own token for a maintainer's approval (*1 workflow awaiting approval*), so neither check reports by itself.",
                '',
                'Either way of finishing it is right:',
                '',
                '- approve the run on the pull request and merge it when it is green;',
                "- merge it without waiting: the commit touches the release's own files and nothing else - ``VERSION``, the three manifests, ``CHANGELOG.md`` and ``release-notes/``.",
                '',
                $refuses
            )
        }
    }

    if ($Pushed) {
        $what = $Because
        if (-not $what) { $what = "the pull request for ``$Branch`` could not be opened" }
        return [pscustomobject]@{
            code  = 1
            why   = $what
            lines = @(
                "### $Tag is published; the pull request that files its notes was not opened",
                '',
                "The release is out and nothing needs undoing. Nothing here is waiting for a person, though - something failed: $what.",
                '',
                'Two things cause that: Settings > Actions > General > "Allow GitHub Actions to create and approve pull requests" was switched off, or master changed one of the release''s own files while this run was publishing.',
                '',
                "The commit is on origin as ``$Branch``: open a pull request from it and merge it, or move VERSION and the three manifests to the next patch yourself. $refuses"
            )
        }
    }

    $what = $Because
    if (-not $what) { $what = "the branch ``$Branch`` could not be pushed" }
    return [pscustomobject]@{
        code  = 1
        why   = $what
        lines = @(
            "### $Tag is published; its notes were not filed",
            '',
            "The release is out and nothing needs undoing. Nothing here is waiting for a person, though - something failed: $what.",
            '',
            "Nothing reached origin, so there is no branch and no pull request: run ``tools/release.ps1 -Action move`` on master's head and open the pull request yourself, or move VERSION and the three manifests to the next patch by hand. $refuses"
        )
    }
}

function Write-Summary {
    param([string[]]$Lines)

    $text = ($Lines -join "`n")
    Write-Output $text
    if ($env:GITHUB_STEP_SUMMARY) { Add-Content -LiteralPath $env:GITHUB_STEP_SUMMARY -Value $text }
}

function Invoke-PrBody {
    param([string]$Tag, [string]$Out)

    if (-not $Tag) { throw 'pr-body needs -Tag: the release that has just been published.' }
    $body = Get-NotesPullRequestBody -Tag $Tag
    if ($Out) {
        # .NET's current directory is not PowerShell's, and Write-Text is [System.IO.File]'s.
        if (-not [System.IO.Path]::IsPathRooted($Out)) { $Out = Join-Path (Get-Location).Path $Out }
        $parent = Split-Path -Parent $Out
        if ($parent -and -not (Test-Path -LiteralPath $parent)) { New-Item -ItemType Directory -Path $parent -Force | Out-Null }
        Write-Text $Out ($body + "`n")
    }
    Write-Output $body
}

function Invoke-Outcome {
    param([string]$Tag, [string]$Branch, [string]$Number, [bool]$Pushed, [bool]$Opened, [bool]$Merged, [string]$Because)

    if (-not $Tag) { throw 'outcome needs -Tag: the release that has just been published.' }
    $outcome = Get-NotesPullRequestOutcome -Tag $Tag -Branch $Branch -Number $Number -Pushed $Pushed -Opened $Opened -Merged $Merged -Because $Because
    Write-Summary $outcome.lines
    # A green run that leaves something for a person says so where a run is glanced at and not only
    # where its summary is read.
    if ($outcome.code -eq 0 -and $outcome.why) { Write-Output "::warning::$($outcome.why)" }
    if ($outcome.code -ne 0) { throw $outcome.why }
}

# ---- ci-commit -----------------------------------------------------------------------------------

function Test-ReleaseOwnCommit {
    param([string]$Root, [string]$Commit)

    # A merge is never one of ours: the workflow squashes.
    $parents = @((@(Invoke-Git $Root @('rev-list', '--parents', '-n', '1', $Commit))[0]) -split ' ')
    if ($parents.Count -ne 2) { return $false }

    $author = @(Invoke-Git $Root @('log', '-1', '--format=%ae', $Commit))
    if ($author.Count -eq 0 -or $author[0] -ne $script:BotEmail) { return $false }

    $files = @(Invoke-Git $Root @('diff-tree', '--no-commit-id', '--name-only', '-r', $Commit))
    if ($files.Count -eq 0) { return $false }
    foreach ($file in $files) {
        if ($script:ReleaseOwnFiles -contains $file) { continue }
        $under = $false
        foreach ($prefix in $script:ReleaseOwnPrefixes) { if ($file.StartsWith($prefix)) { $under = $true } }
        if (-not $under) { return $false }
    }
    return $true
}

function Invoke-CiCommit {
    param([string]$Root, [string]$Sha)

    $commit = $Sha
    if (-not $commit) { $commit = 'HEAD' }
    $commit = @(Invoke-Git $Root @('rev-parse', $commit))[0]

    $skipped = @()
    # A cap, because a walk with no end is a worse failure than a wait: five is more release
    # pull requests in a row than can land without a release between them.
    for ($i = 0; $i -lt 5; $i++) {
        if (-not (Test-ReleaseOwnCommit -Root $Root -Commit $commit)) { break }
        $skipped += $commit
        $commit = @(Invoke-Git $Root @('rev-parse', "$commit^"))[0]
    }

    foreach ($one in $skipped) {
        Write-Output "$($one.Substring(0, 7)) is the release's own commit - the github-actions bot's, touching nothing but the release's own files - and has no ci run of its own."
    }
    Write-Output "ci is read from $($commit.Substring(0, 7))."
    Write-Pair 'ci_sha' $commit
    Write-Pair 'skipped' "$($skipped.Count)"
}

# ---- the self-test --------------------------------------------------------------------------------

function Invoke-SelfTest {
    function Confirm {
        param([string]$What, [scriptblock]$Body)

        try {
            & $Body
            $script:selfPasses++
            Write-Host "  ok    $What"
        }
        catch {
            $script:selfFailures += "$What : $($_.Exception.Message)"
            Write-Host "  FAIL  $What : $($_.Exception.Message)"
        }
    }

    $script:selfFailures = @()
    $script:selfPasses = 0

    $scratch = Join-Path ([System.IO.Path]::GetTempPath()) ("release-selftest-" + [guid]::NewGuid().ToString('n').Substring(0, 8))
    New-Item -ItemType Directory -Path $scratch | Out-Null
    $me = $PSCommandPath

    # Each case is this same script, in a child process, so that what is tested is the exit code
    # and the words a workflow would see and not a function call. The child must not inherit
    # $GITHUB_OUTPUT, or every scratch repository's key=value would land in the real run's outputs.
    $host_ = 'powershell'
    if ($PSVersionTable.PSEdition -eq 'Core') { $host_ = 'pwsh' }
    $realOutput = $env:GITHUB_OUTPUT
    $env:GITHUB_OUTPUT = ''
    # outcome writes the run's summary where a workflow names one; the cases below must not write
    # into the real one.
    $realSummary = $env:GITHUB_STEP_SUMMARY
    $env:GITHUB_STEP_SUMMARY = ''
    # And no colour from the children, so that a refusal a case reads - and a person reads in the
    # log of a red run - is the sentence and not the sentence inside escape sequences. PowerShell
    # 7.2 and later honour it; 5.1 paints nothing anyway.
    $realNoColour = $env:NO_COLOR
    $env:NO_COLOR = '1'

    function Run {
        param([string]$Root, [string[]]$Arguments)

        # 2>&1, because what a case asserts about a refusal is the sentence, and a refusal writes
        # it to stderr. The preference is local: a child that fails is the point here, not an error.
        $ErrorActionPreference = 'Continue'
        $output = & $host_ -NoProfile -NonInteractive -File $me -Repository $Root @Arguments 2>&1
        return [pscustomobject]@{ code = $LASTEXITCODE; text = (@($output | ForEach-Object { "$_" }) -join "`n") }
    }

    # PowerShell wraps a long error at the console's width and breaks a word in half to do it, so
    # an assertion about a refusal's sentence must not depend on where the break landed. Three
    # things go from both sides before they are compared: the ANSI colour sequences pwsh's concise
    # view paints the whole block with, every space, and the two characters that view draws the
    # wrap with - it prefixes each wrapped line of a message with `      | ` and underlines the
    # line that threw with `~`. What is left is the sentence, however the console cut it.
    function Flat {
        param([string]$Text)

        return (($Text -replace '\u001b\[[0-9;]*[A-Za-z]', '') -replace '[\s|~]', '')
    }

    function Seed {
        param([string]$Root, [string]$Version = '1.2.3')

        New-Item -ItemType Directory -Path (Join-Path $Root 'release-notes/unreleased') -Force | Out-Null
        New-Item -ItemType Directory -Path (Join-Path $Root 'lib/agent-core/include/agent') -Force | Out-Null
        Write-Text (Join-Path $Root 'VERSION') "$Version`n"
        Write-Text (Join-Path $Root 'release-notes/unreleased/.gitkeep') ''
        Write-Text (Join-Path $Root 'lib/agent-core/include/agent/Version.h') "#pragma once`n`n#define AGENT_CORE_VERSION `"$Version`"`n"
        Write-Text (Join-Path $Root 'lib/agent-core/library.json') "{`n  `"name`": `"agent-core`",`n  `"version`": `"$Version`",`n  `"license`": `"MIT`"`n}`n"
        Write-Text (Join-Path $Root 'lib/agent-core/idf_component.yml') "## a comment with version: v0.0.1 in it`nversion: `"$Version`"`ndescription: scratch`n"
        Write-Text (Join-Path $Root 'CHANGELOG.md') "# Changelog`n`nThe preamble.`n`n## v$Version`n`nNothing yet.`n`n## v1.2.2 - the one before`n`nSomething.`n"

        $ErrorActionPreference = 'Continue'
        & git -C $Root init --quiet --initial-branch=master 2>$null | Out-Null
        & git -C $Root config user.name 'Scratch' | Out-Null
        & git -C $Root config user.email 'scratch@example.invalid' | Out-Null
        # The scratch repository's files are written with LF here; without this git says so, five
        # times per commit, and the self-test's output is then mostly warnings.
        & git -C $Root config core.autocrlf false | Out-Null
        & git -C $Root add -A | Out-Null
        & git -C $Root commit --quiet -m 'the scratch repository' | Out-Null
        & git -C $Root update-ref refs/remotes/origin/master HEAD | Out-Null
    }

    # A note landed by a merge commit at a given moment, the way a task's pull request lands it.
    function Land {
        param([string]$Root, [string]$Name, [string]$Text, [string]$When)

        $ErrorActionPreference = 'Continue'
        $branch = "task/$($Name -replace '\.md$', '')"
        & git -C $Root checkout --quiet -b $branch | Out-Null
        Write-Text (Join-Path $Root "release-notes/unreleased/$Name") "$Text`n"
        & git -C $Root add -A | Out-Null
        $env:GIT_AUTHOR_DATE = $When
        $env:GIT_COMMITTER_DATE = $When
        & git -C $Root commit --quiet -m "the line of $Name" | Out-Null
        & git -C $Root checkout --quiet master | Out-Null
        & git -C $Root merge --quiet --no-ff -m "Merge $branch" $branch | Out-Null
        Remove-Item Env:GIT_AUTHOR_DATE, Env:GIT_COMMITTER_DATE
        & git -C $Root update-ref refs/remotes/origin/master HEAD | Out-Null
    }

    function New-Scratch {
        param([string]$Name)

        $root = Join-Path $scratch $Name
        New-Item -ItemType Directory -Path $root | Out-Null
        Seed -Root $root
        return $root
    }

    Write-Host 'tools/release.ps1 --self-test, against a scratch repository:'

    # 1. The rails hold on a tree that is in order.
    $a = New-Scratch 'in-order'
    Confirm 'check passes on a tree whose version is in one place' {
        $r = Run -Root $a -Arguments @('-Action', 'check')
        if ($r.code -ne 0) { throw "exit $($r.code): $($r.text)" }
        if ($r.text -notmatch 'VERSION 1\.2\.3') { throw "did not name the version: $($r.text)" }
    }

    # 2. A manifest that disagrees is the rail of deliverable 1.
    $b = New-Scratch 'manifest-adrift'
    Write-Text (Join-Path $b 'lib/agent-core/library.json') "{`n  `"name`": `"agent-core`",`n  `"version`": `"1.2.2`",`n  `"license`": `"MIT`"`n}`n"
    Confirm 'check fails when a manifest does not say what VERSION says' {
        $r = Run -Root $b -Arguments @('-Action', 'check')
        if ($r.code -eq 0) { throw 'it passed' }
        if ($r.text -notmatch 'library\.json says 1\.2\.2 where VERSION says 1\.2\.3') { throw "did not name the file: $($r.text)" }
    }

    # 3. And the changelog's top section is headed with it.
    $c = New-Scratch 'changelog-adrift'
    Write-Text (Join-Path $c 'CHANGELOG.md') "# Changelog`n`n## Unreleased`n`nNothing yet.`n"
    Confirm 'check fails when the changelog still says Unreleased' {
        $r = Run -Root $c -Arguments @('-Action', 'check')
        if ($r.code -eq 0) { throw 'it passed' }
        if ($r.text -notmatch 'Unreleased') { throw "did not quote the heading: $($r.text)" }
    }

    # 4. The format of a line.
    $d = New-Scratch 'bad-lines'
    Write-Text (Join-Path $d 'release-notes/unreleased/90.md') "- a bullet marker`n"
    Confirm 'a line that carries a list marker is refused' {
        $r = Run -Root $d -Arguments @('-Action', 'check')
        if ($r.code -eq 0) { throw 'it passed' }
        if ($r.text -notmatch 'list marker') { throw "did not say why: $($r.text)" }
    }
    Write-Text (Join-Path $d 'release-notes/unreleased/90.md') ("x" * ($script:MaxNoteLength + 1) + "`n")
    Confirm 'a line past the bound is refused' {
        $r = Run -Root $d -Arguments @('-Action', 'check')
        if ($r.code -eq 0) { throw 'it passed' }
        if ($r.text -notmatch "the bound is $script:MaxNoteLength") { throw "did not say the bound: $($r.text)" }
    }
    Write-Text (Join-Path $d 'release-notes/unreleased/90.md') "one paragraph`n`nand a second`n"
    Confirm 'a line that is two paragraphs is refused' {
        $r = Run -Root $d -Arguments @('-Action', 'check')
        if ($r.code -eq 0) { throw 'it passed' }
        if ($r.text -notmatch 'one paragraph') { throw "did not say why: $($r.text)" }
    }

    # 5. Nothing to release.
    $e = New-Scratch 'nothing-waiting'
    Confirm 'a release with no waiting line is refused, in one sentence' {
        $r = Run -Root $e -Arguments @('-Action', 'plan')
        if ($r.code -eq 0) { throw 'it published' }
        if ($r.text -notmatch 'There is nothing to release') { throw "did not say why: $($r.text)" }
    }

    # 6. The tag of the version already exists: the version was not moved on.
    $f = New-Scratch 'tag-already'
    Land -Root $f -Name '52.md' -Text 'The button publishes.' -When '2026-11-13T09:00:00Z'
    & git -C $f tag v1.2.3 | Out-Null
    Confirm 'a release whose tag exists is refused, and the sentence says how to finish it' {
        $r = Run -Root $f -Arguments @('-Action', 'plan')
        if ($r.code -eq 0) { throw 'it published' }
        if ($r.text -notmatch 'The tag v1\.2\.3 already exists') { throw "did not say why: $($r.text)" }
        if ($r.text -notmatch 'move VERSION and the three manifests to 1\.2\.4') { throw "did not say how to finish it: $($r.text)" }
    }

    # 6b. The same fact one step earlier, on a pull request's own tree, which is where it is cheap:
    # VERSION naming a version that is already tagged means the pull request the last release
    # opened has not landed, and a task that merges meanwhile files its notes under a version that
    # is already out (task p1.26-79). Four states of a tree, in the order it reaches them, and
    # then the rehearsal, which refuses nothing and must still run.
    $f2 = New-Scratch 'version-already-tagged'
    Confirm 'check passes where there is no tag at all' {
        $r = Run -Root $f2 -Arguments @('-Action', 'check')
        if ($r.code -ne 0) { throw "exit $($r.code): $($r.text)" }
    }

    & git -C $f2 tag v1.2.2 | Out-Null
    Confirm 'and where the version it names is not among the tags' {
        $r = Run -Root $f2 -Arguments @('-Action', 'check')
        if ($r.code -ne 0) { throw "exit $($r.code): $($r.text)" }
        if ($r.text -notmatch 'VERSION 1\.2\.3') { throw "did not name the version: $($r.text)" }
    }

    & git -C $f2 tag v1.2.3 | Out-Null
    Confirm 'and refuses it once that version is tagged, naming what has to be merged first' {
        $r = Run -Root $f2 -Arguments @('-Action', 'check')
        if ($r.code -eq 0) { throw 'it passed' }
        if ((Flat $r.text) -notmatch 'v1\.2\.3isalreadytagged') { throw "did not say why: $($r.text)" }
        if ((Flat $r.text) -notmatch 'hastobemergedbeforethisone') { throw "did not say what to do: $($r.text)" }
        if ((Flat $r.text) -notmatch 'threemanifeststo1\.2\.4') { throw "did not name the next version: $($r.text)" }
    }

    Confirm 'and the release''s own pull request passes, because its version is the next one' {
        Write-Text (Join-Path $f2 'VERSION') "1.2.4`n"
        foreach ($carrier in Get-VersionCarriers $f2) { Set-CarriedVersion -Root $f2 -Carrier $carrier -Version '1.2.4' }
        Open-ChangelogSection -Root $f2 -Version '1.2.4'
        $r = Run -Root $f2 -Arguments @('-Action', 'check')
        if ($r.code -ne 0) { throw "exit $($r.code): $($r.text)" }
        if ($r.text -notmatch 'VERSION 1\.2\.4') { throw "did not name the new version: $($r.text)" }
    }

    Confirm 'and a dry run rehearses on a tree whose version is tagged, refusing nothing' {
        $r = Run -Root $f -Arguments @('-Action', 'plan', '-DryRun')
        if ($r.code -ne 0) { throw "exit $($r.code): $($r.text)" }
        if ($r.text -notmatch 'release=false') { throw "it was not a rehearsal: $($r.text)" }
        if ($r.text -notmatch 'The tag v1\.2\.3 already exists') { throw "it did not rehearse the refusal: $($r.text)" }
    }

    # 7. A ref that is not master.
    $g = New-Scratch 'another-ref'
    Land -Root $g -Name '52.md' -Text 'The button publishes.' -When '2026-11-13T09:00:00Z'
    Confirm 'a release from a ref that is not master is refused' {
        $r = Run -Root $g -Arguments @('-Action', 'plan', '-Ref', 'task/p1.11-52')
        if ($r.code -eq 0) { throw 'it published' }
        if ($r.text -notmatch "'task/p1\.11-52' is not master") { throw "did not say why: $($r.text)" }
    }
    Confirm 'and a dry run may name one, and refuses nothing' {
        $r = Run -Root $g -Arguments @('-Action', 'plan', '-Ref', 'task/p1.11-52', '-DryRun')
        if ($r.code -ne 0) { throw "exit $($r.code): $($r.text)" }
        if ($r.text -notmatch 'release=false') { throw "did not say it releases nothing: $($r.text)" }
        if ($r.text -notmatch 'full=0\.0\.0-dryrun\+') { throw "did not name the dry run's version: $($r.text)" }
        if ($r.text -notmatch 'would refuse a release') { throw "did not rehearse the refusal: $($r.text)" }
    }

    # 8. Two lines compile into What's new in the order the tasks MERGED, not the order of names.
    $h = New-Scratch 'two-lines'
    Land -Root $h -Name '90.md' -Text 'The second one by name, merged first.' -When '2026-11-13T09:00:00Z'
    Land -Root $h -Name '10.md' -Text 'The first one by name, merged second.' -When '2026-11-13T10:00:00Z'
    Confirm 'two lines compile into What''s new in merge order' {
        $r = Run -Root $h -Arguments @('-Action', 'notes')
        if ($r.code -ne 0) { throw "exit $($r.code): $($r.text)" }
        $bullets = @(($r.text -split "`n") | Where-Object { $_ -like '- *' })
        if ($bullets.Count -ne 2) { throw "got $($bullets.Count) bullet(s): $($r.text)" }
        if ($bullets[0] -notmatch 'merged first') { throw "the order is not the merge order: $($r.text)" }
        if ($bullets[1] -notmatch 'merged second') { throw "the order is not the merge order: $($r.text)" }
    }
    Confirm 'and the release itself is planned, from master''s head' {
        $r = Run -Root $h -Arguments @('-Action', 'plan')
        if ($r.code -ne 0) { throw "exit $($r.code): $($r.text)" }
        if ($r.text -notmatch 'release=true') { throw "not a release: $($r.text)" }
        if ($r.text -notmatch 'tag=v1\.2\.3') { throw "wrong tag: $($r.text)" }
        if ($r.text -notmatch 'lines=2') { throw "wrong count: $($r.text)" }
    }

    # 8b. And they are published as a file of the release, WHATSNEW.md, held to its shape before
    # anything is uploaded (task p1.22-73). Through the door, with a real file, because what the
    # workflow runs is the action and what a person reading a stopped release has is the sentence.
    $whatsnew = Join-Path $scratch 'WHATSNEW.md'

    function Shaped {
        param([string]$Raw, [bool]$WithMark = $false)

        # Raw, and not Write-Text: a CRLF written here must still be a CRLF when it is read.
        [System.IO.File]::WriteAllText($whatsnew, $Raw, (New-Object System.Text.UTF8Encoding($WithMark)))
        return (Run -Root $a -Arguments @('-Action', 'whatsnew', '-File', $whatsnew))
    }

    function Unshaped {
        param([string]$Raw, [string]$Says, [string]$Names, [bool]$WithMark = $false)

        $r = Shaped -Raw $Raw -WithMark $WithMark
        if ($r.code -eq 0) { throw "it passed: $($r.text)" }
        if ((Flat $r.text) -notmatch [regex]::Escape((Flat $Says))) { throw "did not say '$Says': $($r.text)" }
        if ($Names -and (Flat $r.text) -notmatch [regex]::Escape((Flat $Names))) { throw "did not name '$Names': $($r.text)" }
    }

    Confirm 'the bullets of a release are a WHATSNEW.md of the right shape' {
        $r = Shaped "- **A bold beginning.** A line with ``code`` in it, and nothing else.`n- A second bullet.`n  And its continuation.`n"
        if ($r.code -ne 0) { throw "exit $($r.code): $($r.text)" }
        if ((Flat $r.text) -notmatch 'holdsitsshape') { throw "it said: $($r.text)" }
        if ((Flat $r.text) -notmatch 'Aboldbeginning') { throw "it did not print the file: $($r.text)" }
    }

    Confirm 'a line of WHATSNEW.md that is not a bullet stops the release, with the line' {
        Unshaped -Raw "- a bullet`nand a line that is not one`n" `
            -Says 'neither a bullet nor' -Names 'and a line that is not one'
    }

    Confirm 'a WHATSNEW.md past the bound stops the release, with the bound' {
        $bullet = '- ' + ('x' * ($script:MaxNoteLength - 2)) + "`n"
        $over = $bullet * [int][math]::Ceiling($script:MaxWhatsNewBytes / $bullet.Length + 1)
        Unshaped -Raw $over -Says "the bound is $script:MaxWhatsNewBytes" -Names ''
    }

    Confirm 'markup beyond bold and code stops the release, with the line and what it carries' {
        foreach ($pair in @(
                @('- a bullet with [a link](https://example.invalid) in it', 'a link'),
                @('- a bullet with <b>a tag</b> in it', 'a tag'),
                @('- a bullet with _emphasis_ in it', 'an underscore'),
                @('- a bullet with *one asterisk* in it', 'an asterisk'),
                @('- a bullet | with a column in it', 'a pipe'),
                @('- a bullet with an unclosed `code span in it', 'never closed')
            )) {
            Unshaped -Raw ($pair[0] + "`n") -Says $pair[1] -Names $pair[0]
        }
    }

    Confirm 'and a WHATSNEW.md that is not LF, or carries a byte-order mark, stops it too' {
        Unshaped -Raw "- a bullet`r`n" -Says 'carriage return' -Names ''
        Unshaped -Raw "- a bullet`n" -Says 'byte-order mark' -Names '' -WithMark $true
    }

    Confirm 'and a waiting line with a link in it stops the notes before the file is written' {
        $i = New-Scratch 'markup-in-a-line'
        Land -Root $i -Name '90.md' -Text 'A line that sends a person to [the page](https://example.invalid).' -When '2026-11-25T09:00:00Z'
        $out = Join-Path $scratch 'never-written.md'
        $r = Run -Root $i -Arguments @('-Action', 'notes', '-Out', $out)
        if ($r.code -eq 0) { throw 'it passed' }
        if ((Flat $r.text) -notmatch 'carriesalink') { throw "did not say why: $($r.text)" }
        if (Test-Path -LiteralPath $out) { throw 'it wrote the file anyway' }

        # And the same line is a red check on its own pull request, which is where it is cheap.
        $r = Run -Root $i -Arguments @('-Action', 'check')
        if ($r.code -eq 0) { throw 'check passed' }
        if ((Flat $r.text) -notmatch 'carriesalink') { throw "check did not say why: $($r.text)" }
    }

    # 8b. The flashing table of the release's notes, and the lines that are one board's own
    # (task p1.28-84). release.yml `cat`s what this writes into NOTES.md, so this is the only test
    # there is of which boards a release offers and under what names.
    function New-FakeRelease {
        param([string]$Name, [string[]]$Boards, [string]$Tag = 'v1.2.3')

        $dir = Join-Path $scratch $Name
        New-Item -ItemType Directory -Path $dir -Force | Out-Null
        foreach ($board in $Boards) {
            foreach ($suffix in @('', '-merged')) {
                Write-Text (Join-Path $dir "meshmaster-agent-$board-$Tag$suffix.bin") "not an image`n"
            }
        }
        return $dir
    }

    Confirm 'the notes'' table has a row a board, in the matrix''s order, with both of its file names' {
        # Out of order on disk on purpose: the rows follow $script:BoardLabels and not the listing.
        $dir = New-FakeRelease -Name 'three-boards' -Boards @('thinknode_m7', 'heltec_v3', 'heltec_v4')
        $out = Join-Path $scratch 'boards-three.md'
        $r = Run -Root $h -Arguments @('-Action', 'boards', '-Dir', $dir, '-Tag', 'v1.2.3', '-Out', $out)
        if ($r.code -ne 0) { throw "exit $($r.code): $($r.text)" }
        $text = Read-Text $out
        $rows = @(($text -split "`n") | Where-Object { $_ -match '^\| (Heltec|ThinkNode)' })
        if ($rows.Count -ne 3) { throw "expected three rows, got $($rows.Count): $text" }
        if ($rows[0] -notmatch '^\| Heltec V3 ') { throw "the first row is not the V3's: $($rows[0])" }
        if ($rows[2] -notmatch '^\| ThinkNode M7 ') { throw "the last row is not the M7's: $($rows[2])" }
        foreach ($board in @('heltec_v3', 'heltec_v4', 'thinknode_m7')) {
            foreach ($name in @("meshmaster-agent-$board-v1.2.3-merged.bin", "meshmaster-agent-$board-v1.2.3.bin")) {
                if ($text -notmatch [regex]::Escape("``$name``")) { throw "the table does not name $name : $text" }
            }
        }
    }

    Confirm 'and the M7 carries the line that nobody has run it and the line of what its image links' {
        $dir = New-FakeRelease -Name 'm7-lines' -Boards @('heltec_v3', 'thinknode_m7')
        $out = Join-Path $scratch 'boards-m7.md'
        $r = Run -Root $h -Arguments @('-Action', 'boards', '-Dir', $dir, '-Tag', 'v1.2.3', '-Out', $out)
        if ($r.code -ne 0) { throw "exit $($r.code): $($r.text)" }
        # The FILE and not the child's console: these two lines are long, and a console wraps.
        $text = Read-Text $out
        if ($text -notmatch 'Nobody who releases this firmware has run a ThinkNode M7\.') { throw "no unrun line: $text" }
        if ($text -notmatch 'LGPL-3\.0-or-later') { throw "no licence line: $text" }
        if ($text -notmatch '47b401f1de546118b03c18b5689dedec45871f2d') { throw "the licence line does not name the commit: $text" }
        # One line each, and about the M7 and no other board.
        if (@(($text -split "`n") | Where-Object { $_ -match 'Nobody who releases' }).Count -ne 1) { throw "not one unrun line: $text" }
        if (@(($text -split "`n") | Where-Object { $_ -match 'link a copyleft library' }).Count -ne 1) { throw "not one licence line: $text" }
        if ($text -match 'Heltec V3''s two files link') { throw "the licence line is not the M7's alone: $text" }
    }

    Confirm 'a board whose files the release does not carry gets neither a row nor a line' {
        $dir = New-FakeRelease -Name 'two-boards' -Boards @('heltec_v3', 'heltec_v4')
        $r = Run -Root $h -Arguments @('-Action', 'boards', '-Dir', $dir, '-Tag', 'v1.2.3')
        if ($r.code -ne 0) { throw "exit $($r.code): $($r.text)" }
        if ($r.text -match 'ThinkNode') { throw "it named a board the release does not carry: $($r.text)" }
        if ($r.text -match 'Nobody who releases') { throw "it carried the unrun line anyway: $($r.text)" }
    }

    Confirm 'a file for a board the script has no name for stops the release, naming the board' {
        $dir = New-FakeRelease -Name 'a-stranger' -Boards @('heltec_v3', 'some_board')
        $r = Run -Root $h -Arguments @('-Action', 'boards', '-Dir', $dir, '-Tag', 'v1.2.3')
        if ($r.code -eq 0) { throw 'it published a file nobody named' }
        if ((Flat $r.text) -notmatch "nonamefortheboard'some_board'") { throw "did not say why: $($r.text)" }
    }

    Confirm 'and an empty release directory stops it too, rather than printing an empty table' {
        $dir = New-FakeRelease -Name 'nothing-built' -Boards @()
        $r = Run -Root $h -Arguments @('-Action', 'boards', '-Dir', $dir, '-Tag', 'v1.2.3')
        if ($r.code -eq 0) { throw 'it made a table of nothing' }
        if ((Flat $r.text) -notmatch 'nothingtomakeaflashingtableof') { throw "did not say why: $($r.text)" }
    }

    # The one case that is about THIS repository and not about a scratch one: a board the release
    # tooling publishes and the table has no name for would stop a release at the step above, and
    # the place to find that out is a pull request.
    Confirm 'every board build_release.py publishes has a name in the table' {
        $py = Read-Text (Join-Path $PSScriptRoot 'release/build_release.py')
        if ($py -notmatch '(?m)^BOARDS = \(([^)]*)\)') { throw 'build_release.py has no BOARDS tuple' }
        $boards = @([regex]::Matches($Matches[1], '"([^"]+)"') | ForEach-Object { $_.Groups[1].Value })
        if ($boards.Count -lt 2) { throw "read $($boards.Count) board(s) out of BOARDS" }
        foreach ($board in $boards) {
            if (-not $script:BoardLabels.Contains($board)) { throw "BOARDS has '$board' and `$script:BoardLabels has no name for it" }
        }
        foreach ($board in @($script:BoardLabels.Keys)) {
            if ($boards -notcontains $board) { throw "`$script:BoardLabels names '$board' and BOARDS does not publish it" }
        }
        # And the order is one order, so the notes' table is the matrix's order.
        if ((@($script:BoardLabels.Keys) -join ',') -ne ($boards -join ',')) {
            throw "the two lists are in different orders: $(@($script:BoardLabels.Keys) -join ',') and $($boards -join ',')"
        }
    }

    # And every board on the two per-board lists is a board that exists.
    Confirm 'the per-board lines are about boards the release publishes' {
        foreach ($board in @($script:BoardsNobodyHasRun)) {
            if (-not $script:BoardLabels.Contains($board)) { throw "`$script:BoardsNobodyHasRun names '$board', which is no board of this release" }
        }
        foreach ($board in @($script:BoardLinks.Keys)) {
            if (-not $script:BoardLabels.Contains($board)) { throw "`$script:BoardLinks names '$board', which is no board of this release" }
        }
    }

    # 9. A release asked for from a commit that is not master's head.
    Confirm 'a release from a commit behind master''s head is refused' {
        & git -C $h update-ref refs/remotes/origin/master HEAD | Out-Null
        & git -C $h checkout --quiet 'HEAD~1' | Out-Null
        $r = Run -Root $h -Arguments @('-Action', 'plan')
        & git -C $h checkout --quiet master | Out-Null
        if ($r.code -eq 0) { throw 'it published' }
        if ($r.text -notmatch "is not it") { throw "did not say why: $($r.text)" }
    }

    # 10. The move after a release.
    $stamp = [datetime]::new(2026, 11, 13, 12, 34, 0, [System.DateTimeKind]::Utc)
    Confirm 'after a release the lines are archived, the version moves on, the changelog opens the next section' {
        $sha = (& git -C $h rev-parse HEAD).Trim()
        $r = Run -Root $h -Arguments @('-Action', 'move', '-Sha', $sha, '-At', '2026-11-13T12:34:00Z')
        if ($r.code -ne 0) { throw "exit $($r.code): $($r.text)" }

        $archive = Join-Path $h 'release-notes/v1.2.3.md'
        if (-not (Test-Path -LiteralPath $archive)) { throw 'no release-notes/v1.2.3.md' }
        $published = Read-Text $archive
        if ($published -notmatch '(?m)^# v1\.2\.3$') { throw "the archive is not headed with the version: $published" }
        if ($published -notmatch 'merged first') { throw "the archive lost a line: $published" }
        if ($published -notmatch '2026-11-13 12:34 UTC') { throw "the archive is not stamped: $published" }
        $order = $published.IndexOf('merged first'), $published.IndexOf('merged second')
        if ($order[0] -gt $order[1]) { throw 'the archive is not in merge order' }

        $waiting = @(Get-ChildItem -LiteralPath (Join-Path $h 'release-notes/unreleased') -Filter '*.md' -File)
        if ($waiting.Count -ne 0) { throw "release-notes/unreleased/ still holds $($waiting.Count) file(s)" }
        if (-not (Test-Path -LiteralPath (Join-Path $h 'release-notes/unreleased/.gitkeep'))) { throw 'the .gitkeep went with them' }

        if ((Read-Text (Join-Path $h 'VERSION')).Trim() -ne '1.2.4') { throw 'VERSION did not move on' }
        foreach ($carrier in Get-VersionCarriers $h) {
            $carried = Get-CarriedVersion -Root $h -Carrier $carrier
            if ($carried -ne '1.2.4') { throw "$($carrier.path) says $carried and not 1.2.4" }
        }

        $changelog = Read-Text (Join-Path $h 'CHANGELOG.md')
        $headings = @(($changelog -split "`n") | Where-Object { $_ -like '## *' })
        if ($headings[0] -ne '## v1.2.4') { throw "the changelog's top section is '$($headings[0])'" }
        if ($headings[1] -ne '## v1.2.3') { throw "the released section is not second: '$($headings[1])'" }
    }

    Confirm 'and the rails hold again on what the move left' {
        $r = Run -Root $h -Arguments @('-Action', 'check')
        if ($r.code -ne 0) { throw "exit $($r.code): $($r.text)" }
        if ($r.text -notmatch 'VERSION 1\.2\.4') { throw "did not name the new version: $($r.text)" }
    }

    Confirm 'and the next release refuses, because nothing is waiting again' {
        $r = Run -Root $h -Arguments @('-Action', 'plan')
        if ($r.code -eq 0) { throw 'it published' }
        if ($r.text -notmatch 'There is nothing to release') { throw "did not say why: $($r.text)" }
    }

    # 11. The ci is green gate at the release after: the bot's commit has no ci run of its own.
    Confirm 'the ci gate reads the commit below the release''s own pull request' {
        & git -C $h add -A | Out-Null
        & git -C $h -c "user.name=$script:BotName" -c "user.email=$script:BotEmail" commit --quiet -m 'Release notes: v1.2.3' | Out-Null
        $below = (& git -C $h rev-parse 'HEAD~1').Trim()
        $r = Run -Root $h -Arguments @('-Action', 'ci-commit')
        if ($r.code -ne 0) { throw "exit $($r.code): $($r.text)" }
        if ($r.text -notmatch "ci_sha=$below") { throw "did not walk back to $below : $($r.text)" }
        if ($r.text -notmatch 'skipped=1') { throw "did not count the commit it skipped: $($r.text)" }
    }

    Confirm 'and stops at a commit that is somebody else''s, or touches anything else' {
        Write-Text (Join-Path $h 'README.md') "a change of a file that is not the release's own`n"
        & git -C $h add -A | Out-Null
        & git -C $h -c "user.name=$script:BotName" -c "user.email=$script:BotEmail" commit --quiet -m 'something else' | Out-Null
        $head = (& git -C $h rev-parse HEAD).Trim()
        $r = Run -Root $h -Arguments @('-Action', 'ci-commit')
        if ($r.code -ne 0) { throw "exit $($r.code): $($r.text)" }
        if ($r.text -notmatch "ci_sha=$head") { throw "it walked past a commit of its own: $($r.text)" }
        if ($r.text -notmatch 'skipped=0') { throw "it skipped something: $($r.text)" }
    }

    Confirm 'and at a release-shaped commit that is a person''s, because ci ran on that one' {
        Write-Text (Join-Path $h 'VERSION') "1.2.5`n"
        foreach ($carrier in Get-VersionCarriers $h) { Set-CarriedVersion -Root $h -Carrier $carrier -Version '1.2.5' }
        & git -C $h add -A | Out-Null
        & git -C $h commit --quiet -m 'a bigger step, by hand' | Out-Null
        $head = (& git -C $h rev-parse HEAD).Trim()
        $r = Run -Root $h -Arguments @('-Action', 'ci-commit')
        if ($r.code -ne 0) { throw "exit $($r.code): $($r.text)" }
        if ($r.text -notmatch "ci_sha=$head") { throw "it walked past a person's commit: $($r.text)" }
    }

    # 12. How the step that files the notes ends (task p1.12-54). Four endings, one place: the
    # function is called here rather than through a child process because what is asserted is
    # exactly its two outputs, the exit code and the summary's first line. The case after them
    # holds the door: a red ending really does end the step.
    function Ending {
        param([bool]$Pushed, [bool]$Opened, [bool]$Merged, [string]$Because = '')

        return Get-NotesPullRequestOutcome -Tag 'v1.2.3' -Branch 'release/v1.2.3' -Number '58' `
            -Pushed $Pushed -Opened $Opened -Merged $Merged -Because $Because
    }

    Confirm 'pushed, opened, not merged: the run is green and the first line names the pull request' {
        $o = Ending -Pushed $true -Opened $true -Merged $false
        if ($o.code -ne 0) { throw "it ended $($o.code): $($o.lines[0])" }
        if ($o.lines[0] -notmatch 'pull request #58') { throw "the first line does not name it: $($o.lines[0])" }
        if ($o.lines[0] -notmatch 'v1\.2\.3 is published') { throw "the first line does not say the release is out: $($o.lines[0])" }
        if ($o.lines[0] -notmatch 'for a person to merge') { throw "the first line does not say what is left: $($o.lines[0])" }
    }

    Confirm 'and it names the checks master requires, and both ways to finish it' {
        $text = (Ending -Pushed $true -Opened $true -Merged $false).lines -join "`n"
        foreach ($check in $script:MasterRequires) {
            if ($text -notmatch [regex]::Escape($check)) { throw "it does not name $check : $text" }
        }
        if ($text -notmatch 'awaiting approval') { throw "it does not say GitHub holds the run: $text" }
        if ($text -notmatch 'merge it when it is green') { throw "it does not offer the first way: $text" }
        if ($text -notmatch 'merge it without waiting') { throw "it does not offer the second way: $text" }
    }

    Confirm 'not pushed: the run is red, with its own sentence' {
        $o = Ending -Pushed $false -Opened $false -Merged $false
        if ($o.code -eq 0) { throw "it ended green: $($o.lines[0])" }
        if ($o.why -notmatch 'release/v1\.2\.3` could not be pushed') { throw "the sentence is not the branch's: $($o.why)" }
        if ($o.lines[0] -notmatch 'its notes were not filed') { throw "the first line is not its own: $($o.lines[0])" }
    }

    Confirm 'pushed but not opened: the run is red, with the other sentence' {
        $o = Ending -Pushed $true -Opened $false -Merged $false
        if ($o.code -eq 0) { throw "it ended green: $($o.lines[0])" }
        if ($o.why -notmatch 'could not be opened') { throw "the sentence is not the pull request's: $($o.why)" }
        if ($o.lines[0] -notmatch 'was not opened') { throw "the first line is not its own: $($o.lines[0])" }
    }

    Confirm 'and the move''s own failure is the sentence that ending carries' {
        $o = Ending -Pushed $false -Opened $false -Merged $false -Because 'the move itself failed: nothing to move'
        if ($o.code -eq 0) { throw 'it ended green' }
        if ($o.why -ne 'the move itself failed: nothing to move') { throw "the step's own words were lost: $($o.why)" }
    }

    Confirm 'merged: one line, and nothing is left for anybody' {
        $o = Ending -Pushed $true -Opened $true -Merged $true
        if ($o.code -ne 0) { throw "it ended $($o.code)" }
        if ($o.lines.Count -ne 1) { throw "$($o.lines.Count) lines where one will do" }
        if ($o.lines[0] -notmatch 'went to master as pull request #58') { throw "it does not say so: $($o.lines[0])" }
        if ($o.why) { throw "it left something for a person: $($o.why)" }
    }

    # The two sentences this task took out, where the release of 13 November put them: a setting
    # nobody had touched, offered as the reason a pull request that exists was not merged.
    Confirm 'no ending blames a switched-off setting for a pull request that exists' {
        foreach ($state in @(@($true, $true, $false), @($true, $true, $true))) {
            $text = (Ending -Pushed $state[0] -Opened $state[1] -Merged $state[2]).lines -join "`n"
            if ($text -match 'create and approve pull requests') { throw "it still offers the setting: $text" }
            if ($text -match 'master changed one of') { throw "it still offers master moving: $text" }
        }
        $text = (Ending -Pushed $true -Opened $false -Merged $false).lines -join "`n"
        if ($text -notmatch 'create and approve pull requests') { throw "the setting is gone from where it IS the cause: $text" }
    }

    Confirm 'the pull request says which checks master requires, and not that no check runs' {
        $body = Get-NotesPullRequestBody -Tag 'v1.2.3'
        if ($body -match 'No check runs') { throw "it still says no check runs: $body" }
        foreach ($check in $script:MasterRequires) {
            if ($body -notmatch [regex]::Escape($check)) { throw "it does not name $check : $body" }
        }
        if ($body -notmatch 'awaiting approval') { throw "it does not say GitHub holds the run: $body" }
        if ($body -notmatch 'approve the run') { throw "it does not offer the first way: $body" }
        if ($body -notmatch 'merge it without waiting') { throw "it does not offer the second way: $body" }
    }

    Confirm 'and the door ends the step on a red ending and not on a green one' {
        $threw = ''
        try { & $me -Action outcome -Tag 'v1.2.3' -Branch 'release/v1.2.3' | Out-Null }
        catch { $threw = $_.Exception.Message }
        if (-not $threw) { throw 'a branch that was never pushed ended the step green' }
        if ($threw -notmatch 'could not be pushed') { throw "it ended with: $threw" }

        $green = @(& $me -Action outcome -Tag 'v1.2.3' -Branch 'release/v1.2.3' -Number '58' -Pushed -Opened)
        if (($green -join "`n") -notmatch 'pull request #58 is left for a person to merge') { throw "the green ending said: $($green -join "`n")" }
        if (($green -join "`n") -notmatch '::warning::') { throw 'a green run with something left on it says nothing where a run is glanced at' }
    }

    if (-not $env:RELEASE_SELFTEST_KEEP) { Remove-Item -LiteralPath $scratch -Recurse -Force -ErrorAction SilentlyContinue }
    else { Write-Host "the scratch repositories are in $scratch" }
    $env:GITHUB_OUTPUT = $realOutput
    $env:GITHUB_STEP_SUMMARY = $realSummary
    # Through .NET, because `$env:NO_COLOR = $null` leaves the old value where it stands and an
    # empty NO_COLOR is still a NO_COLOR: a session that had none must come out with none.
    [System.Environment]::SetEnvironmentVariable('NO_COLOR', $realNoColour)

    Write-Host ''
    if ($script:selfFailures.Count -gt 0) {
        Write-Host "$($script:selfPasses) passed, $($script:selfFailures.Count) FAILED."
        throw ($script:selfFailures -join "`n")
    }
    Write-Host "$($script:selfPasses) cases, all green."
}

# ---- the door --------------------------------------------------------------------------------------

if ($SelfTest) {
    Invoke-SelfTest
    return
}

if (-not $Action) { throw 'Name an -Action (check, plan, notes, whatsnew, boards, move, pr-body, outcome, ci-commit) or -SelfTest. Get-Help .\tools\release.ps1 -Detailed.' }

$root = Resolve-Root $Repository

switch ($Action) {
    'check' { Invoke-Check -Root $root }
    'plan' { Invoke-Plan -Root $root -Ref $Ref -IsDryRun ([bool]$DryRun) }
    'notes' { Invoke-Notes -Root $root -Out $Out }
    'whatsnew' { Invoke-WhatsNew -File $File }
    'boards' { Invoke-Boards -Dir $Dir -Tag $Tag -Out $Out }
    'move' { Invoke-Move -Root $root -Sha $Sha -At $At }
    'pr-body' { Invoke-PrBody -Tag $Tag -Out $Out }
    'outcome' { Invoke-Outcome -Tag $Tag -Branch $Branch -Number $Number -Pushed ([bool]$Pushed) -Opened ([bool]$Opened) -Merged ([bool]$Merged) -Because $Because }
    'ci-commit' { Invoke-CiCommit -Root $root -Sha $Sha }
}
