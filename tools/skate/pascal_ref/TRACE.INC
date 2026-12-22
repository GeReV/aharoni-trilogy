{ Included into the traced copy of SKATE.PAS, after MAIN4.INC, by tools/skate/pascal_trace. The record it writes is
  described by tools/skate/trace_format.py. }

var
  trace_StateFile: file;

{$F+}
{ Where ReadScan would wait for a key. }
procedure trace_Wait;
begin
  Kbd.DumpPages(Vga.ShownHi div 75);
end;

{ Called wherever the original waits for the clock. Place: 0 eng_WaitNextFrame, 1 a scene without a pace. }
procedure trace_Step(Place: Byte);
var
  Cmd: Char;
  A, B, C: LongInt;
begin
  BlockWrite(trace_StateFile, Place, 1);
  BlockWrite(trace_StateFile, act_Puffs, Ofs(game_Event) + 2 - Ofs(act_Puffs));
  BlockWrite(trace_StateFile, scr_X, Ofs(Sprites) - Ofs(scr_X));
  BlockWrite(trace_StateFile, ActorTop, Ofs(DataFile) - Ofs(ActorTop));
  BlockWrite(trace_StateFile, Page, 1);
  BlockWrite(trace_StateFile, game_LastScan, 1);
  BlockWrite(trace_StateFile, LastSlot, 2);
  BlockWrite(trace_StateFile, game_Level, 1);
  BlockWrite(trace_StateFile, RandSeed, 4);
  BlockWrite(trace_StateFile, Sound.SongTicks, 2);
  BlockWrite(trace_StateFile, Sound.MasterVol, 2);
  BlockWrite(trace_StateFile, Sound.SoundOn, 1);
  BlockWrite(trace_StateFile, game_Detail, 1);

  Kbd.NextUpdate;
  Sound.Ticks(10);

  while Kbd.NextCommand(Cmd, A, B, C) do
    case Cmd of
      'G':
        begin
          ply_X := A;
          ply_Y := B;
          ply_Y2 := B;
          ply_State := PS_AIR_RIGHT;
          ply_Facing := 8;
          ply_VY := 0;
        end;
      'P': Kbd.DumpPages(Vga.ShownHi div 75);
      'S':
        case A of
          1: hud_SetEnergy(B);
          2:
            begin
              ply_Lives := B;
              hud_DrawLives;
            end;
          3: hud_SetScore(B);
          4: wpn_Weapon := B;
          5: Actors[B].HP := C;
          6: lvl_ObjFlag[B] := C <> 0;
          7: hud_AddItem(B, C);
        end;
      'E':
        begin
          System.Close(trace_StateFile);
          Kbd.CloseDumps;
          Sound.CloseChips;
          Halt(0);
        end;
    end;
end;
{$F-}

{ First of all: the start of a trace never depends on what was in memory. }
procedure trace_Init;
begin
  if (Ofs(game_Event) + 2 - Ofs(act_Puffs) <> 254) or (Ofs(Sprites) - Ofs(scr_X) <> 11212)
    or (Ofs(DataFile) - Ofs(ActorTop) <> 4202) or (Ofs(Kbd.KeyDown) < Ofs(Sound.SoundOn))
    or (Ofs(Kbd.KeyDown) < Ofs(game_Level)) or (Ofs(Kbd.KeyDown) < Ofs(Vga.ShownHi)) then
  begin
    WriteLn('trace: the variables are not where they were');
    Halt(1);
  end;

  FillChar(act_Puffs, Ofs(Kbd.KeyDown) - Ofs(act_Puffs), 0);
  Engine.TraceStep := trace_Step;
  Kbd.WaitHook := trace_Wait;
  Assign(trace_StateFile, 'STATE.BIN');
  Rewrite(trace_StateFile, 1);
  Kbd.OpenDumps;
  Sound.OpenChips;
end;

{ After InitGame: the script's settings, as the menu would make them. }
procedure trace_Settings;
begin
  if Kbd.Mute <> 0 then
    Menu.ToggleSound;

  while game_Detail <> Kbd.Detail do
    Menu.CycleDetail;
end;
