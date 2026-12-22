unit Kbd;
{ Stand-in for the game's keyboard unit, used only by tools/skate/pascal_trace: keys come from SCRIPT.TXT, not from
  the keyboard, which is left alone. The ring and KeyDown behave as INT 9 makes them behave in the original. The
  script is compiled by tools/skate/trace_format.py: a line of settings, then "UPDATE LETTER A B C" lines. }
{$S-}
interface

(*CONSTANTS*)
var
  { First: the main program zeroes everything from its own variables to here. }
  KeyDown: array[1..100] of Boolean;
  { the script's settings }
  Seed: LongInt;
  SoundMode, Mute, Detail, Intro, StartLevel, Quiet, FlagCount: Byte;
  Flags: array[1..100] of Byte;
  { called where ReadScan would wait for a key }
  WaitHook: procedure;

function KeyPressed: Boolean;
procedure Flush;
function ReadScan: Byte;
procedure Install;
procedure Uninstall;
{ Starts the next update: its key commands take effect. }
procedure NextUpdate;
{ Takes the next command of this update that the main program must carry out: G, S, P or E. }
function NextCommand(var Cmd: Char; var A, B, C: LongInt): Boolean;
{ The shown page's number, both pages' four planes, and the palette, to PIX.BIN. }
procedure DumpPages(Shown: Byte);
procedure OpenDumps;
procedure CloseDumps;

implementation

var
  Ring: array[1..16] of Byte;
  RingRead, RingWrite: Byte;
  Waits: array[0..63] of Byte;                  { answers to key waits }
  WaitRead, WaitWrite: Byte;
  Script: Text;
  PixFile: file;
  Update, NextAt: Word;
  NextCmd: Char;
  Arg: array[1..3] of LongInt;
  HaveNext: Boolean;
  Buf: array[0..19199] of Byte;

procedure Fetch;
var
  I: Byte;
begin
  HaveNext := not SeekEof(Script);

  if HaveNext then
  begin
    Read(Script, NextAt);
    Read(Script, NextCmd);                      { the space }
    Read(Script, NextCmd);

    for I := 1 to 3 do
      Read(Script, Arg[I]);
  end;
end;

procedure Press(Scan: Byte);
begin
  KeyDown[Scan] := True;

  if not (Scan in NoBufferSet) then
  begin
    Ring[RingWrite] := Scan;
    Inc(RingWrite);

    if RingWrite > 16 then
      RingWrite := 1;

    if RingWrite = RingRead then
    begin
      Inc(RingRead);

      if RingRead > 16 then
        RingRead := 1;
    end;
  end;
end;

function KeyPressed: Boolean;
begin
  KeyPressed := RingWrite <> RingRead;
end;

procedure Flush;
begin
  RingWrite := RingRead;
end;

function ReadScan: Byte;
begin
  if RingWrite <> RingRead then
  begin
    ReadScan := Ring[RingRead];
    Inc(RingRead);

    if RingRead > 16 then
      RingRead := 1;
  end
  else
  begin
    WaitHook;

    if WaitRead <> WaitWrite then
    begin
      ReadScan := Waits[WaitRead];
      WaitRead := (WaitRead + 1) mod 64;
    end
    else
      ReadScan := 28;
  end;
end;

procedure Install;
begin
end;

procedure Uninstall;
begin
end;

{ D, U and W: the keyboard's own commands. }
procedure KeyCommands;
begin
  while HaveNext and (NextAt = Update) and (NextCmd in ['D', 'U', 'W']) do
  begin
    case NextCmd of
      'D': Press(Arg[1]);
      'U': KeyDown[Arg[1]] := False;
      'W':
        begin
          Waits[WaitWrite] := Arg[1];
          WaitWrite := (WaitWrite + 1) mod 64;
        end;
    end;

    Fetch;
  end;
end;

procedure NextUpdate;
begin
  Inc(Update);
  KeyCommands;
end;

function NextCommand(var Cmd: Char; var A, B, C: LongInt): Boolean;
begin
  KeyCommands;
  NextCommand := HaveNext and (NextAt = Update);

  if HaveNext and (NextAt = Update) then
  begin
    Cmd := NextCmd;
    A := Arg[1];
    B := Arg[2];
    C := Arg[3];
    Fetch;
  end;
end;

procedure DumpPages(Shown: Byte);
var
  Page, Plane: Byte;
  I: Word;
begin
  BlockWrite(PixFile, Shown, 1);

  for Page := 0 to 1 do
    for Plane := 0 to 3 do
    begin
      Port[$3CE] := 4;
      Port[$3CF] := Plane;
      Move(Mem[$A000:Word(Page) * 19200], Buf, 19200);
      BlockWrite(PixFile, Buf, 19200);
    end;

  Port[$3CE] := 4;
  Port[$3CF] := 0;
  Port[$3C7] := 0;

  for I := 0 to 767 do
    Buf[I] := Port[$3C9];

  BlockWrite(PixFile, Buf, 768);
end;

procedure OpenDumps;
begin
  Assign(PixFile, 'PIX.BIN');
  Rewrite(PixFile, 1);
end;

procedure CloseDumps;
begin
  System.Close(PixFile);
end;

var
  I: Byte;

begin
  FillChar(KeyDown, SizeOf(KeyDown), 0);
  RingRead := 1;
  RingWrite := 1;
  WaitRead := 0;
  WaitWrite := 0;
  Update := 0;
  Assign(Script, 'SCRIPT.TXT');
  Reset(Script);
  Read(Script, Seed, SoundMode, Mute, Detail, Intro, StartLevel, Quiet, FlagCount);

  for I := 1 to FlagCount do
    Read(Script, Flags[I]);

  ReadLn(Script);
  Fetch;
  KeyCommands;
end.
