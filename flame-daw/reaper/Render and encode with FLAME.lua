--[[
  Render and encode with FLAME

  Renders the project with REAPER's most recent render settings (set those to
  WAV or FLAC at 44.1 or 48 kHz), then encodes every rendered file to CBR MP3
  with the FLAME command-line encoder, next to the original.

  This leaves REAPER's own MP3 encoder alone, so nothing inside REAPER.app is
  modified, and it sidesteps REAPER halving the sample rate for 64 kbps stereo
  (FLAME only works at 44.1 or 48 kHz).

  Setup: build FLAME's command-line encoder (see README.md) and point
  FLAME_PATH at it. Then Actions > Show action list > New action > Load
  ReaScript, and pick this file.
]]

---------------------------------------------------------------- settings --
local FLAME_PATH   = "/usr/local/bin/flame"  -- FLAME's lame binary (renamed so it can't be mistaken for stock LAME)
local BITRATE_KBPS = 64                      -- FLAME's sweet spot is 64-96 kbps
local FORCE_MONO   = false                   -- true: downmix to mono MP3 (adds -m m)
local KEEP_RENDER  = true                    -- false: delete the WAV/FLAC after a successful encode
local EXTRA_ARGS   = ""                      -- e.g. '--tt "Episode 12" --ta "My Show"'
------------------------------------------------------------------------------

local function quote(s)
  if reaper.GetOS():match("^Win") then return '"' .. s .. '"' end
  return "'" .. s:gsub("'", "'\\''") .. "'"
end

local function file_exists(p)
  local f = io.open(p, "rb")
  if f then f:close() return true end
  return false
end

if not file_exists(FLAME_PATH) then
  reaper.MB("FLAME encoder not found at:\n" .. FLAME_PATH ..
            "\n\nEdit FLAME_PATH at the top of this script.", "Render and encode with FLAME", 0)
  return
end

-- File: Render project, using the most recent render settings, auto-close render dialog
reaper.Main_OnCommand(42230, 0)

local _, targets = reaper.GetSetProjectInfo_String(0, "RENDER_TARGETS", "", false)
local report, failures = {}, 0

for path in targets:gmatch("[^;]+") do
  if path:lower():match("%.wav$") or path:lower():match("%.flac$") or path:lower():match("%.aiff?$") then
    if file_exists(path) then
      local mp3 = path:gsub("%.[^.]+$", "") .. ".mp3"
      local cmd = table.concat({
        quote(FLAME_PATH), "--quiet --cbr -b", tostring(BITRATE_KBPS),
        FORCE_MONO and "-m m" or "", EXTRA_ARGS, quote(path), quote(mp3) }, " ")
      local out = reaper.ExecProcess(cmd, 0) or ""
      local code = tonumber(out:match("^(%-?%d+)")) or -1
      if code == 0 and file_exists(mp3) then
        report[#report + 1] = "OK   " .. mp3
        if not KEEP_RENDER then os.remove(path) end
      else
        failures = failures + 1
        report[#report + 1] = "FAIL " .. path .. "\n     " .. out:gsub("\n", "\n     ")
      end
    end
  else
    report[#report + 1] = "skip " .. path .. " (render to WAV, FLAC or AIFF for FLAME)"
  end
end

if #report == 0 then report[1] = "Nothing was rendered." end
reaper.ShowConsoleMsg("Render and encode with FLAME (" .. BITRATE_KBPS .. " kbps CBR):\n" ..
                      table.concat(report, "\n") .. "\n")
if failures > 0 then
  reaper.MB(failures .. " file(s) failed to encode; see the ReaScript console.", "Render and encode with FLAME", 0)
end
