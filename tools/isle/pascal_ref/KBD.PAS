unit Kbd;
{ Stand-in for the game's keyboard unit, used only by tools/isle/pascal_trace: keys and the mouse come from SCRIPT.TXT,
  not from the hardware, which is left alone. The ring and the flags behave as INT 9 makes them behave in the original,
  and Driver answers as the mouse driver. The script is compiled by tools/isle/trace_format.py: a line of settings, then
  "STEP LETTER A B C D" lines.

  It also holds all variables of the tracer: the main program must have none of its own, because AddScore reads the bytes
  before the table of scores. }
{$S-}
interface

(*CONSTANTS*)
var
  { First: the main program zeroes everything from its own variables to here. }
  Down: array[1..100] of Boolean;
  Queue: array[1..QUEUE_SIZE] of Byte;
  ReadPos, WritePos: Byte;
  { the script's settings }
  Seed: LongInt;
  Speaker, InHebrew, UseMouse, Detail, Fast, Intro, StartIsland, Race, Flag, Still, Peaceful: Byte;
  { called wherever the game would wait; Place: 0 to 2 for the clock, 3 for a choice of the player }
  StepHook: procedure(Place: Byte);
  Step: LongInt;
  { of the timer, since the start }
  TickNumber: LongInt;
  StateFile: file;

function KeyWaiting: Boolean;
procedure Flush;
function ReadKey: Byte;
procedure Install;
procedure Remove;
function TakeKey(ScanCode: Byte): Boolean;

{ In place of INT 33h. }
procedure Driver(var RegAX, RegBX, RegCX, RegDX: Word);
{ Starts the next step: its keys and mouse take effect. }
procedure NextStep;
{ Takes the next command of this step that the main program must carry out: N, S, P or E. }
function NextCommand(var Cmd: Char; var A, B, C, D: LongInt): Boolean;
{ At a choice, when nothing waits: the next answer of the script, or Esc. }
procedure Answer;
{ The shown page's number, both pages' four planes, and the palette, to PIX.BIN. }
procedure DumpPages(Shown: Byte);
procedure LogCall(Call, A, B, C: Byte);
{ In place of a write to a sound chip: 0 the AdLib, 1 the speaker's divisor, 2 its gate, 3 its divisor while the wave goes
  on, 4 the timer's divisor. }
procedure LogChip(Chip, Reg: Byte; Value: Word);
procedure OpenFiles;
procedure CloseFiles;

implementation

const
  MAX_UNANSWERED = 60;

type
  TAnswer = record
    Cmd: Char;
    A, B: Integer;
  end;

var
  { the mouse driver: the place in its units, the buttons that are down, and what function 5 reports }
  MouseX, MouseY: Integer;
  Buttons: Byte;
  Presses, PressX, PressY: array[0..1] of Integer;
  Clicked: Byte;                                { buttons of an answer, which go up at the next step }
  Answers: array[0..255] of TAnswer;
  AnswerRead, AnswerWrite: Byte;
  Unanswered: Integer;
  Script: Text;
  PixFile, CallFile, ChipFile: file;
  NextAt: LongInt;
  NextCmd: Char;
  Arg: array[1..4] of LongInt;
  HaveNext: Boolean;
  Buf: array[0..2399] of Byte;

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

    for I := 1 to 4 do
      Read(Script, Arg[I]);
  end;
end;

procedure Press(Code: Byte);
begin
  Down[Code] := True;

  if not (Code in NotQueued) then
  begin
    Queue[WritePos] := Code;
    Inc(WritePos);

    if WritePos > QUEUE_SIZE then
      WritePos := 1;

    if WritePos = ReadPos then
    begin
      Inc(ReadPos);

      if ReadPos > QUEUE_SIZE then
        ReadPos := 1;
    end;
  end;
end;

procedure PressButton(Button: Byte);
begin
  Buttons := Buttons or (1 shl Button);
  Inc(Presses[Button]);
  PressX[Button] := MouseX;
  PressY[Button] := MouseY;
end;

procedure MoveMouse(X, Y: LongInt);
begin
  if X < 0 then
    X := 0;

  if X > 639 then
    X := 639;

  if Y < 0 then
    Y := 0;

  if Y > 199 then
    Y := 199;

  MouseX := X;
  MouseY := Y;
end;

procedure Driver(var RegAX, RegBX, RegCX, RegDX: Word);
var
  Button: Byte;
begin
  case RegAX of
    0:
      begin
        MoveMouse(320, 96);
        Buttons := 0;
        Presses[0] := 0;
        Presses[1] := 0;
        RegAX := $FFFF;
        RegBX := 2;
      end;

    3:
      begin
        RegBX := Buttons;
        RegCX := MouseX;
        RegDX := MouseY;
      end;

    4: MoveMouse(Integer(RegCX), Integer(RegDX));

    5:
      begin
        Button := RegBX and 1;
        RegAX := Buttons;
        RegBX := Presses[Button];
        RegCX := PressX[Button];
        RegDX := PressY[Button];
        Presses[Button] := 0;
      end;
  end;
end;

function KeyWaiting: Boolean;
begin
  KeyWaiting := WritePos <> ReadPos;
end;

procedure Flush;
begin
  WritePos := ReadPos;
end;

function ReadKey: Byte;
var
  Key: Word;
begin
  while WritePos = ReadPos do
    StepHook(3);

  Key := Queue[ReadPos];
  Down[Key] := False;
  ReadKey := Key;
  Inc(ReadPos);

  if ReadPos > QUEUE_SIZE then
    ReadPos := 1;
end;

procedure Install;
begin
  FillChar(Down, SizeOf(Down), 0);
  ReadPos := 1;
  WritePos := 1;
end;

procedure Remove;
begin
end;

function TakeKey(ScanCode: Byte): Boolean;
begin
  TakeKey := Down[ScanCode];
  Down[ScanCode] := False;
end;

{ A script's mouse stays so far from the right and lower edges that the pointer's picture fits: what does not fit, the
  original draws on the next row, or on the next page, and the C game leaves out. }
procedure ShiftMouse(X, Y: Integer);
begin
  if X > 620 then
    X := 620;

  if Y > 192 then
    Y := 192;

  MoveMouse(X, Y);
end;

{ The keyboard's and the mouse's own commands. }
procedure InputCommands;
begin
  while HaveNext and (NextAt = Step) and (NextCmd in ['D', 'U', 'M', 'B', 'R', 'W', 'C', 'X']) do
  begin
    case NextCmd of
      'D': Press(Arg[1]);
      'U': Down[Arg[1]] := False;
      'M': ShiftMouse(MouseX + Arg[1], MouseY + Arg[2]);
      'B': PressButton(Arg[1]);
      'R': Buttons := Buttons and not (1 shl Arg[1]);
      'W', 'C', 'X':
        begin
          Answers[AnswerWrite].Cmd := NextCmd;
          Answers[AnswerWrite].A := Arg[1];
          Answers[AnswerWrite].B := Arg[2];
          Inc(AnswerWrite);
        end;
    end;

    Fetch;
  end;
end;

procedure NextStep;
begin
  Inc(Step);
  Buttons := Buttons and not Clicked;
  InputCommands;
end;

procedure Answer;
begin
  if Clicked <> 0 then
  begin
    Clicked := 0;                               { this step was its release }
    Exit;
  end;

  if (WritePos <> ReadPos) or (Buttons <> 0) or (Presses[0] <> 0) or (Presses[1] <> 0) then
    Exit;

  if AnswerRead = AnswerWrite then
  begin
    Inc(Unanswered);

    if Unanswered > MAX_UNANSWERED then
    begin
      WriteLn('trace: no answer left at step ', Step);
      CloseFiles;
      Halt(1);
    end;

    Press(SC_ESC);
    Exit;
  end;

  Unanswered := 0;

  with Answers[AnswerRead] do
    case Cmd of
      'W': Press(A);

      'C':
        begin
          MoveMouse(A, B);
          PressButton(0);
          Clicked := 1;
        end;

      'X':
        begin
          PressButton(1);
          Clicked := 2;
        end;
    end;

  Inc(AnswerRead);
end;

function NextCommand(var Cmd: Char; var A, B, C, D: LongInt): Boolean;
begin
  InputCommands;
  NextCommand := HaveNext and (NextAt = Step);

  if HaveNext and (NextAt = Step) then
  begin
    Cmd := NextCmd;
    A := Arg[1];
    B := Arg[2];
    C := Arg[3];
    D := Arg[4];
    Fetch;
  end;
end;

procedure DumpPages(Shown: Byte);
var
  Page, Plane, Part: Byte;
  I: Word;
begin
  BlockWrite(PixFile, Shown, 1);

  for Page := 0 to 1 do
    for Plane := 0 to 3 do
    begin
      Port[$3CE] := 4;
      Port[$3CF] := Plane;

      for Part := 0 to 7 do
      begin
        Move(Mem[$A000:Word(Page) * 19200 + Word(Part) * 2400], Buf, 2400);
        BlockWrite(PixFile, Buf, 2400);
      end;
    end;

  Port[$3CE] := 4;
  Port[$3CF] := 0;
  Port[$3C7] := 0;

  for I := 0 to 767 do
    Buf[I] := Port[$3C9];

  BlockWrite(PixFile, Buf, 768);
end;

procedure LogCall(Call, A, B, C: Byte);
begin
  BlockWrite(CallFile, Step, 4);
  BlockWrite(CallFile, Call, 1);
  BlockWrite(CallFile, A, 1);
  BlockWrite(CallFile, B, 1);
  BlockWrite(CallFile, C, 1);
end;

procedure LogChip(Chip, Reg: Byte; Value: Word);
begin
  BlockWrite(ChipFile, TickNumber, 4);
  BlockWrite(ChipFile, Chip, 1);
  BlockWrite(ChipFile, Reg, 1);
  BlockWrite(ChipFile, Value, 2);
end;

procedure OpenFiles;
begin
  Assign(StateFile, 'STATE.BIN');
  Rewrite(StateFile, 1);
  Assign(PixFile, 'PIX.BIN');
  Rewrite(PixFile, 1);
  Assign(CallFile, 'CALLS.BIN');
  Rewrite(CallFile, 1);
  Assign(ChipFile, 'CHIP.BIN');
  Rewrite(ChipFile, 1);
end;

procedure CloseFiles;
begin
  System.Close(StateFile);
  System.Close(PixFile);
  System.Close(CallFile);
  System.Close(ChipFile);
  System.Close(Output);
end;

begin
  Install;
  Step := 0;
  TickNumber := 0;
  MouseX := 320;
  MouseY := 96;
  Buttons := 0;
  Clicked := 0;
  FillChar(Presses, SizeOf(Presses), 0);
  FillChar(PressX, SizeOf(PressX), 0);
  FillChar(PressY, SizeOf(PressY), 0);
  AnswerRead := 0;
  AnswerWrite := 0;
  Unanswered := 0;
  Assign(Script, 'SCRIPT.TXT');
  Reset(Script);
  ReadLn(Script, Seed, Speaker, InHebrew, UseMouse, Detail, Fast, Intro, StartIsland, Race, Flag, Still, Peaceful);
  Fetch;
end.
