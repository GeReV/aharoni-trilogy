{ Included into the traced copy of ISLE.PAS, after MAIN4.INC, by tools/isle/pascal_trace. The record it writes is
  described by tools/isle/trace_format.py. It has no variables of its own: see KBD.PAS. }

{$F+}
{ Called wherever the original waits, and lets 10 ticks of the timer pass there. Place: 0 WaitSpeed, 1 WaitTwoTicks,
  2 WaitTick, 3 a choice of the player. }
procedure trace_Step(Place: Byte);
var
  Cmd: Char;
  A, B, C, D: LongInt;
begin
  BlockWrite(Kbd.StateFile, Place, 1);
  BlockWrite(Kbd.StateFile, EnemyAlive, 202);
  BlockWrite(Kbd.StateFile, Scores, SizeOf(Scores));
  BlockWrite(Kbd.StateFile, ViewX, 10);
  BlockWrite(Kbd.StateFile, Map, SizeOf(Map));
  BlockWrite(Kbd.StateFile, BuildCount^, SizeOf(Map));
  BlockWrite(Kbd.StateFile, BlockCount^, SizeOf(Map));
  BlockWrite(Kbd.StateFile, Objects, SizeOf(Objects));
  BlockWrite(Kbd.StateFile, Island, 224);
  BlockWrite(Kbd.StateFile, MarkKind, 4);
  BlockWrite(Kbd.StateFile, DrawPageNo, 2);
  BlockWrite(Kbd.StateFile, RandSeed, 4);
  BlockWrite(Kbd.StateFile, KeyControl, 1);
  BlockWrite(Kbd.StateFile, Sound.Track, 2);
  BlockWrite(Kbd.StateFile, Sound.MusicOn, 1);
  BlockWrite(Kbd.StateFile, Sound.EffectsOn, 1);
  BlockWrite(Kbd.StateFile, Sound.Device, 1);
  BlockWrite(Kbd.StateFile, Sound.TickEnabled, 2);
  BlockWrite(Kbd.StateFile, Language, 1);
  BlockWrite(Kbd.StateFile, DetailLevel, 1);
  BlockWrite(Kbd.StateFile, CheatLevel, 2);

  if Place = 3 then
    Kbd.DumpPages(ShownPageNo);

  Sound.Ticks(10);
  Kbd.NextStep;

  while Kbd.NextCommand(Cmd, A, B, C, D) do
    case Cmd of
      'N':
        if A >= KIND_HOME then
        begin
          NewObject(C, D, UnitPic[A], A, ORDER_NONE, True, B, HitPointsOf[A], 0);
          SetUpBuilding(Gac);
        end
        else
          NewUnit(C, D, UnitPic[A], A, ORDER_NONE, B);

      'P': Kbd.DumpPages(ShownPageNo);

      'S':
        case A of
          1: Players[B].Money := C * DOLLAR;
          2: Settings.Level := B;
          3: Turn := B;
          4: Plan.NextAttack := B;
          5: Settings.IslandYears := B;
          6:
            begin
              Settings.FightsWon := B;
              Settings.FightsLost := C;
            end;
          7:
            begin
              Objects[B].X := C;
              Objects[B].Y := D;
            end;
          8: Objects[B].Hp := C;
          9: Objects[B].Strength := C;
          10:
            begin
              Dragons[B].X := C;
              Dragons[B].Y := D;
            end;
          11: Settings.Score := B;
          12: Sound.MusicOn := B <> 0;
        end;

      'E':
        begin
          Kbd.CloseFiles;
          Halt(0);
        end;
    end;

  if Place = 3 then
    Kbd.Answer;
end;
{$F-}

{ First of all: the start of a trace never depends on what was in memory. }
procedure trace_Init;
begin
  Assign(Output, 'RESULT.TXT');
  Rewrite(Output);

  if (Ofs(PointerY) + 2 - Ofs(EnemyAlive) <> 202) or (Ofs(Scores) <> Ofs(PointerY) + 2) or (SizeOf(Scores) <> 170)
    or (Ofs(MapCells) + 2 - Ofs(ViewX) <> 10) or (SizeOf(Objects) <> 22044) or (Ofs(DataFile) - Ofs(Island) <> 224)
    or (Ofs(MarkedUnit) + 2 - Ofs(MarkKind) <> 4) or (Ofs(ShownPageNo) <> Ofs(DrawPageNo) + 1)
    or (Ofs(Kbd.Down) < Ofs(Mouse.KeyControl)) or (Ofs(Kbd.Down) < Ofs(Sound.Track))
    or (Ofs(Kbd.Down) < Ofs(SideNames)) or (Ofs(Kbd.Down) < Ofs(FontHeight)) then
  begin
    WriteLn('trace: the variables are not where they were');
    System.Close(Output);
    Halt(1);
  end;

  FillChar(EnemyAlive, Ofs(Kbd.Down) - Ofs(EnemyAlive), 0);
  ExtraPos := -1;                               { as the engine unit has set it }
  Kbd.StepHook := trace_Step;
  Kbd.OpenFiles;
end;
