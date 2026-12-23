import json,struct
def box(i,cls,rect,**k):
    d=dict(id=i,maxclass=cls,patching_rect=rect);d.update(k);return {"box":d}
def obj(i,text,rect,ni=1,no=1,**k): return box(i,"newobj",rect,text=text,numinlets=ni,numoutlets=no,outlettype=[""]*no,**k)
def msg(i,text,rect): return box(i,"message",rect,text=text,numinlets=2,numoutlets=1,outlettype=[""])
def line(a,o,b,i=0): return {"patchline":{"source":[a,o],"destination":[b,i]}}
ver={"major":9,"minor":0,"revision":0,"architecture":"x64","modernui":1}
sub={"fileversion":1,"appversion":ver,"classnamespace":"box","rect":[100,100,1100,700],"enablehscroll":0,"enablevscroll":0,"openinpresentation":0,
 "boxes":[box("s-in","inlet",[1200,20,30,30],numinlets=0,numoutlets=1,outlettype=[""],comment=""),
  box("s-ui","jsui",[0,0,1100,700],filename="falling_notes.js",numinlets=1,numoutlets=0,parameter_enable=0),
  obj("s-lb","loadbang",[1200,80,60,22],1,1),
  msg("s-win","window flags float, window flags grow, window exec, title Falling Notes",[1200,120,420,22]),
  obj("s-tp","thispatcher",[1200,160,80,22],1,2),
  obj("s-key","key",[1200,200,40,22],0,4),obj("s-kp","prepend keypress",[1200,240,100,22],1,1)],
 "lines":[line("s-in",0,"s-ui"),line("s-lb",0,"s-win"),line("s-win",0,"s-tp"),line("s-key",0,"s-kp"),line("s-kp",0,"s-ui")]}
pat={"patcher":{"fileversion":1,"appversion":ver,"classnamespace":"box","rect":[100,100,700,500],"openinpresentation":1,"devicewidth":170,
 "boxes":[obj("midiin","midiin",[20,20,50,22],1,1),obj("midiout","midiout",[20,60,55,22],1,0),obj("mp","midiparse",[20,100,70,22],1,8),obj("pl","prepend played",[20,140,90,22],1,1),
  obj("dev","live.thisdevice",[120,20,95,22],1,3),msg("rdy","ready",[120,60,45,22]),
  box("btn","live.text",[260,20,140,40],numinlets=1,numoutlets=2,outlettype=["",""],parameter_enable=0,mode=0,text="Open Falling Notes",texton="Open Falling Notes",presentation=1,presentation_rect=[15,65,140,36]),
  obj("t","t b b",[260,80,50,22],1,2),msg("ref","refresh",[320,120,55,22]),msg("open","open",[260,120,40,22]),
  obj("pc","pcontrol",[260,160,60,22],1,1),
  obj("view","p viewer",[120,220,70,22],1,0,patcher=sub)],
 "lines":[line("midiin",0,"midiout"),line("midiin",0,"mp"),line("mp",0,"pl"),line("pl",0,"view"),line("dev",0,"rdy"),line("rdy",0,"view"),line("btn",0,"t"),
  line("t",1,"open"),line("open",0,"pc"),line("pc",0,"view"),line("t",0,"ref"),line("ref",0,"view")]}}
j=json.dumps(pat,indent=1).encode()+b"\x00"
open("Falling Notes.amxd","wb").write(b"ampf"+struct.pack("<I",4)+b"mmmm"+b"meta"+struct.pack("<II",4,0)+b"ptch"+struct.pack("<I",len(j))+j)
