#!/usr/bin/env python3

import json,re,ast,subprocess,pathlib,sys
root=pathlib.Path(__file__).resolve().parents[1]
subprocess.run([sys.executable,str(root/'scripts/generate-localizations.py'),'--check'],check=True)
d=json.loads((root/'src/ui/i18n/catalog.json').read_text(encoding='utf-8'))

# Validate the committed on-device representation, including block boundaries.
import zlib
packed=(root/'src/ui/i18n/CatalogPacked.inc').read_text(encoding='utf8')
english=json.loads('['+packed.split('englishKeys[]={\n',1)[1].split('\n};',1)[0]+']')
assert english==sorted(d)
def numbers(name):
 return list(map(int,packed.split(name+'[]={')[1].split('}')[0].split(',')))
arena=zlib.decompress(bytes(numbers('packedData')))
shift=int(packed.split('packedShift=')[1].split(';')[0])
bases=numbers('packedBases')
offsets=numbers('packedOffsets')
assert len(offsets)==len(d)
for i,(key,row) in enumerate(sorted(d.items())):
 start=bases[i>>shift]+offsets[i]
 expected='\0'.join([row['it'],row['es'],'']).encode('utf-8')
 assert arena.startswith(expected,start),key

# Product identifiers belong in the boot log and the computer-side
# tools. Screen copy should refer to the current device in its language.
for source, translations in d.items():
 for value in (source, *translations.values()):
  if re.search(r'\bMAX\b|(?i:t[- ]?deck)',value):
   raise SystemExit("Hardware name in on-device copy: "+value)

symbols={
    'LV_SYMBOL_BULLET': '•',
    'LV_SYMBOL_AUDIO': '\uf001',
    'LV_SYMBOL_VIDEO': '\uf008',
    'LV_SYMBOL_LIST': '\uf00b',
    'LV_SYMBOL_OK': '\uf00c',
    'LV_SYMBOL_CLOSE': '\uf00d',
    'LV_SYMBOL_POWER': '\uf011',
    'LV_SYMBOL_SETTINGS': '\uf013',
    'LV_SYMBOL_HOME': '\uf015',
    'LV_SYMBOL_DOWNLOAD': '\uf019',
    'LV_SYMBOL_DRIVE': '\uf01c',
    'LV_SYMBOL_REFRESH': '\uf021',
    'LV_SYMBOL_MUTE': '\uf026',
    'LV_SYMBOL_VOLUME_MID': '\uf027',
    'LV_SYMBOL_VOLUME_MAX': '\uf028',
    'LV_SYMBOL_IMAGE': '\uf03e',
    'LV_SYMBOL_TINT': '\uf043',
    'LV_SYMBOL_PREV': '\uf048',
    'LV_SYMBOL_PLAY': '\uf04b',
    'LV_SYMBOL_PAUSE': '\uf04c',
    'LV_SYMBOL_STOP': '\uf04d',
    'LV_SYMBOL_NEXT': '\uf051',
    'LV_SYMBOL_EJECT': '\uf052',
    'LV_SYMBOL_LEFT': '\uf053',
    'LV_SYMBOL_RIGHT': '\uf054',
    'LV_SYMBOL_PLUS': '\uf067',
    'LV_SYMBOL_MINUS': '\uf068',
    'LV_SYMBOL_EYE_OPEN': '\uf06e',
    'LV_SYMBOL_EYE_CLOSE': '\uf070',
    'LV_SYMBOL_WARNING': '\uf071',
    'LV_SYMBOL_SHUFFLE': '\uf074',
    'LV_SYMBOL_UP': '\uf077',
    'LV_SYMBOL_DOWN': '\uf078',
    'LV_SYMBOL_LOOP': '\uf079',
    'LV_SYMBOL_DIRECTORY': '\uf07b',
    'LV_SYMBOL_UPLOAD': '\uf093',
    'LV_SYMBOL_CALL': '\uf095',
    'LV_SYMBOL_CUT': '\uf0c4',
    'LV_SYMBOL_COPY': '\uf0c5',
    'LV_SYMBOL_SAVE': '\uf0c7',
    'LV_SYMBOL_BARS': '\uf0c9',
    'LV_SYMBOL_ENVELOPE': '\uf0e0',
    'LV_SYMBOL_CHARGE': '\uf0e7',
    'LV_SYMBOL_PASTE': '\uf0ea',
    'LV_SYMBOL_BELL': '\uf0f3',
    'LV_SYMBOL_KEYBOARD': '\uf11c',
    'LV_SYMBOL_GPS': '\uf124',
    'LV_SYMBOL_FILE': '\uf15b',
    'LV_SYMBOL_WIFI': '\uf1eb',
    'LV_SYMBOL_BATTERY_FULL': '\uf240',
    'LV_SYMBOL_BATTERY_3': '\uf241',
    'LV_SYMBOL_BATTERY_2': '\uf242',
    'LV_SYMBOL_BATTERY_1': '\uf243',
    'LV_SYMBOL_BATTERY_EMPTY': '\uf244',
    'LV_SYMBOL_USB': '\uf287',
    'LV_SYMBOL_BLUETOOTH': '\uf293',
    'LV_SYMBOL_TRASH': '\uf2ed',
    'LV_SYMBOL_EDIT': '\uf304',
    'LV_SYMBOL_BACKSPACE': '\uf55a',
    'LV_SYMBOL_SD_CARD': '\uf7c2',
    'LV_SYMBOL_NEW_LINE': '\uf8a2',
    'LV_SYMBOL_DUMMY': '\uf8ff',
}
token=re.compile(r'//[^\n]*|/\*[\s\S]*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|\bLV_SYMBOL_\w+\b')
def literal(t):return t.startswith('"') or t in symbols
def value(t):
 if t in symbols:return symbols[t]
 s=ast.literal_eval(t)
 if '\\x' in t:
  try:return s.encode('latin1').decode('utf8')
  except (UnicodeDecodeError,UnicodeEncodeError):pass
 return s

internal={'JACCE_UI_AUDIT','[audit] page %d arg %lu: body %d px, overflow %d px\n',
          '[ui] unlocked\n','[ui] app %s\n','[ui] locked\n',
          'phone','contacts','sms','lxmf','rrc','settings','games','steps','mesh','messages','lora','btchat','%06lu',
          '0123456789abcdefABCDEF','0123456789abcdef',
          'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-',
          '%A %d %b','%a','%d %b','%s --','%s%s %d%%','ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789','%02u','ABCDEFG R#0123456789/','C4','E4','G4','200 ms',' ms','BT'}
internal.update({"device_name","lxmf_name","rrc_name","hub_host","hub_port","rrc_hub","wifi_ssid","SSID","wifi_password","ntp_server","espnow","ESP-NOW","USB","SIM","PIN","PUK"," KiB / "," KiB","250 ms","%u","%s","CDEF","GABR","CDEFGAB","PIN PUK USSD"})
internal.update({"/who","/topic","/list","/ping","/help","nick","connect","clear","disconnect","quit","help"})
internal.update({"A7682E","CMS 332","GPS","WiFi DHCP DNS IPv4",".htm"})
internal.update({"int:/", "int:/extracted-file", "microSD"})
internal.update({"%s\nRAM  %u/%u     UI  %u/%u\nPSRAM  %u/%u KiB", "%s  %u/%u", "%s   %u %s",
                 "KiB","CMUX","IMS","APN","U22"})
internal.update({"%u %c","BKMG","FileTree.inc","mod:/","/Modem","/Modem/","%d/%m/%Y %H:%M","C:/", " KiB ", " /Modem/", "microSD /Modem/"})
internal.update({".mp3", ".amr"})
internal.update({"RX ","  /  TX "," kb/s"," Hz"," mV"})

internal.update({"alarm","library","calc","calendar","tasks","player","stream","notes","files","navigation","ping","traceroute","PING","TRACEROUTE","DNS...","USB · ","ssh","rss","stepgoal","game_audio","BLE ","%.12g","DEG","RAD","AC","SCI","pi","ans","sin(","cos(","tan(","sqrt(","log(","ln(","exp(","abs(","%04d-%02d-%02d","/Voice","/Voice/voice-","/Voice/",".wav","SSH","RSS","https://","http://","/extracted-file",".copy",".pbm",".zip",".epub",".html",".xhtml",".txt",".md",".csv",".log",".bounds","%lf %lf %lf %lf","%.5f, %.5f"})
internal.update({" A7682E", "Metro Olografix\nAbruzzo Off-Grid", "Reticulum License"})
internal.update(re.findall(r'"([^"\n]*)"', '\n'.join(l for l in (root/'src/ui/apps/Settings.cpp').read_text(encoding='utf-8').splitlines() if 'auto* credit = line(' in l or 'std::string upstream = ' in l)))
internal.update({"AT","CellularSettings.inc","GSM / GPRS / EDGE","LTE GSM GPRS EDGE 4G 2G"})
files=[root/'src/ui/apps/CellularSettings.inc',root/'src/ui/apps/FileTree.inc']+list((root/'src/ui').glob('*.cpp'))+list((root/'src/ui/apps').glob('*.cpp'))
# Product identifiers, wire commands and terminal prompts stay literal.
internal.update({"*** BitchX  /help  /quit\n/server irc.ircnet.com 6667 nick #room\n","/server host [port] [nick] [#room]","/nick <nick>","/join #room"," TLS"," TCP","/server +host 6697","/tls","/ircv3","on"," on"," off","/sasl","/pass","/sasl <user>","/nick","/nick ","/join ","/quit","/exit","/bye"})
internal.update({"/if","/unless","/repeat","/fe","/fec","dcc","script","DCC TCP IPv4 | TLS OFF\n/dcc chat nick | /query =nick\n/dcc send nick file | /dcc get nick\n/dcc accept nick | /dcc reject\n/dcc list | /dcc close\nSD /jacce/dcc-outbox/ /jacce/dcc-inbox/","/alias hi {local x $0; if ($x) {msg $x Hi} {echo /hi nick}}\n/unless ($C == #room) {echo $C}\n/fe (a b) x {echo $x}\n/fec (abc) x {echo $x}\n/repeat 2 {echo $N}"})
internal.update({"/ircuser","/ircname","/ircuser","/ircuser","/bhelp","scan","/scan [#room] [mask] | /u | /scano /scann /scanv /scani /scanf /scans\n/chops /nops /chanst /ostat /showidle /nwhois /nwhowas /wholeft\n/adduser /unuser /userlist /shit /unshit /shitlist\n/who #room | /names #room","/jnw"," -hide"})
internal.update({"/notify","/unnotify","/orignick","/userinfo","/p","/uping","/set","ctcp ","info ","orignick ","notify ","notify -","ping ","/bx ","/dme","/query =nick","/dca","/dcg","/dcs","/dcx","action ","*** NOTIFY ","*** PING ","*** CTCP "})
internal.update({"ms ","split","always","/split ","/me "})
internal.update({"/away","/away ","set","/ircuser user | /ircname name\n/ajoin #a,#b /ajoinlist /unajoin #b\n/notify +nick /notify -nick /orignick nick\n/set ctcp on | /userinfo text\n/awaymsg text /awaylog msgs,notices /back\n/ignore mask [public,msgs,notices,ctcp] /tignore nick 300 /unignore nick\n/ig /igt /igh /ight /unig /unigh"})
internal.update({"/for","/do","/while","/until","/switch","/push","/pop","/shift","/unshift","/alias hi {local x $0; if ($x) {msg $x Hi} {echo /hi nick}}\n/unless ($C == #room) {echo $C}\n/fe (a b) x {echo $x}\n/fec (abc) x {echo $x}\n/repeat 2 {echo $N}\n/for (local i 0,$i < 3,@ i++) {echo $i}\n/while /until /do /switch /break /continue /return"})
internal.update({"sd","/host","/host ","/deoper","/deoper ","/randomnick","bx","rel","/rel | /relm -list | /relm -num 0 nick\n/relm -notice nick | /relmt #room\n/relc /relcr /reld /reli /reln /rels /relt /relw\n/relsd /relsm /relsn /relst /relsw\n/wilm /wiln /wilc /wilcr","/lkw","PART ","/raw","/quote","/xquote"})
internal.update({"DCC TCP IPv4 | TLS OFF\n/dcc chat nick | /query =nick\n/dcc send nick file | /dcc get nick\n/dcc resume nick | /dcc accept nick | /dcc reject\n/dcc list | /dcc close\nSD /jacce/dcc-outbox/ /jacce/dcc-inbox/"})
internal.add("Lilygo T-Deck MAX")  # Hardware model, identical in every language
internal.update({"/on","/hook","/about","/revisions","BitchX 1.2.1 / jacceOS - Colten Edwards (panasync), Kevin Easton (caf)","/flush","/cleartab","/flush","/on public \"* #room *hello*\" {echo $0 $2-}\n/on msg \"Ada *\" {echo $0 $1-}\n/on -msg \"Ada *\"\n/on ^notice \"* spam*\" {}","previous","last","goto ","query "})
internal.update({"mode","/who #room | /bantype normal|better|host|domain\n/bk nick reason | /kb /bki /kbi\n/tbk nick 60 | /tkb nick 60\n/modelock #room +nt | /tlock #room text\n/showlock /clearlock #room\n/addword #room text | /wordlist /unbanword #room text"})
internal.update({"/save","/saveirc","/savelist","/load","/reload"})
internal.update({"/sping","/bx sping ","/ds","/offers","/nochat","/sleep","/pause","/type","/xtype","/beep","/reset","/eval","/xeval","/evalserver","/unload","/purge","/dump","/xecho","/cdhelp","/ehelp"})
internal.update({"external","sasl","/sasl user | /sasl external | /sasl off\n/server +host 6697 nick\nEXTERNAL PEM SD /jacce/irc/client.crt /jacce/irc/client.key"})
internal.update({"/cset"})
internal.update({"/usershow","/url","http"," /tban -list"})
internal.update({"/cancel","/input","/input_char"," [/cancel]","/foreach","/parsekey","/stack","assign","alias","push","pop"})
internal.update({"/hubs /connect /nick /rooms /join /part /next /prev /close\n/msg /notice /query /me /clear /list /who /names /topic /history /whois /ping\n/help hub /mode /op /deop /voice /devoice /kick /ban /invite\n/coda /coda forza /coda svuota /logo /quit","who","names","part","leave","me"})
internal.update({"/wait","-c ","/bx wait ","/bx flush","/oops","sm","PRIVMSG "," :Oops, wrong recipient.","/msay","/mtopic","TOPIC ","/abort","/which","/alias ","*** WAIT "})
internal.update({"/newnick","/newuser","/newnick nick user [name] | /newuser user [name]","/ov","/ov off","/ov on","on hide","hide","/ov on [hide] | off","*oper*","/ov on hide","/cdcc","cdcc ","/ircuser user | /ircname name\n/newnick nick user [name] | /newuser user [name]\n/ov on [hide] | off\n/ajoin #a,#b /ajoinlist /unajoin #b\n/notify +nick /notify -nick /orignick nick\n/set ctcp on | /userinfo text\n/awaymsg text /awaylog msgs,notices /back\n/ignore mask [public,msgs,notices,ctcp] /tignore nick 300 /unignore nick\n/ig /igt /igh /ight /unig /unigh","chathistory","/chathistory 30 | latest #room * 30\n/chathistory before|after|around #room msgid=ID 30\n/chathistory between #room timestamp=A timestamp=B 30\n/chathistory targets timestamp=A timestamp=B 30","cdcc","/cdcc offer file [text] | list | doffer #N | describe #N text\n/cdcc on | off | stats | queue list | queue remove nick\n/ctcp nick CDCC LIST | /ctcp nick CDCC SEND #N\n/cdcc send nick #N | /dcc accept nick","DCC TCP IPv4 | TLS OFF | /help cdcc\n/dcc chat nick | /query =nick\n/dcc send nick file | /dcc get nick\n/dcc resume nick | /dcc accept nick | /dcc reject\n/dcc list | /dcc close\nSD /jacce/dcc-outbox/ /jacce/dcc-inbox/","msgs"})
internal.update({"/paste","/paste 1-3 [#room]","forward","/forward nick | /forward #room | /unforward\nPRIVMSG -> NOTICE\n/setar d | /setar pattern | /setar - | /clearauto\n/set auto_response on | /set nick_completion_type 0-3"})
internal.update({"/clink","/cwho","/cwhom","/cboot","/cmsg","/csay","DCC TCP IPv4 | TLS OFF | /help cdcc\n/dcc party nick [off] | /clink nick\n/cwho /cwhom /csay text /cmsg nick text /cboot nick\n/dcc close nick [chat|file]\n/dcc chat nick | /query =nick\n/dcc send nick file | /dcc get nick\n/dcc resume nick | /dcc accept nick | /dcc reject\n/dcc list | /dcc close\nSD /jacce/dcc-outbox/ /jacce/dcc-inbox/"})
internal.update({"/bx sed ","SED ","/stub","/stub alias|assign name file.irc","/more","/more file.txt","\n/more","/stub ","/call","*** ALIAS ","/notice","/xtra","/privmsg","/encrypt","-key"," OFF"," ON","/dns","/nslookup","abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-.:","/dns nick | /nslookup host","/bx dns ","/ctoggle","/shook","/pretend","/redirect","/redirect nick whois|whowas|names target","/debug","/xdebug","/debugmsg","-msg","msg","all","hook"," +alias"," -alias"," +hook"," -hook"," +msg"," -msg","/debuguser","/user","/debugfunc"," /on "," /assign ","/debughash","/names ","/768 /window ","/digraph","/digraph e' | /digraph xy X | /digraph -xy","/obits","BitchX / RIP\nJason Higham (ssshooter)\nMiles Wilson (sellfone)\nAmy Elizabeth Haskew (turtlex)\nMarc Casillo (frash)\nMatthew Luberto (void)","/usleep","usleep ","/more file.txt | /stub alias name file.irc\n/dns nick | /nslookup host | /digraph e'\n/ircuser user | /ircname name\n/newnick nick user [name] | /newuser user [name]\n/ov on [hide] | off\n/ajoin #a,#b /ajoinlist /unajoin #b\n/notify +nick /notify -nick /orignick nick\n/set ctcp on | /userinfo text\n/awaymsg text /awaylog msgs,notices /back\n/ignore mask [public,msgs,notices,ctcp] /tignore nick 300 /unignore nick\n/ig /igt /igh /ight /unig /unigh","DCC TCP IPv4 | TLS OFF | /help cdcc\n/dcc party nick [off] | /clink nick | /ctoggle\n/cwho /cwhom /csay text /cmsg nick text /cboot nick\n/dcc close nick [chat|file]\n/dcc chat nick | /query =nick\n/dcc send nick file | /dcc get nick\n/dcc resume nick | /dcc accept nick | /dcc reject\n/dcc list | /dcc close\nSD /jacce/dcc-outbox/ /jacce/dcc-inbox/","encrypt","SED / BitchX 1.2.1 / LEGACY\n/encrypt nick -key\n/encrypt #room -key\n/encrypt nick (OFF) | /encrypt","/mult Ada,Bob reason | /fk mask reason\n/kickidle /lk /mk /mb /mkb /mknu\n/review N | /review clear (60s)\n/mop /mdop /mvoice /mdvoice [#room] [mask]\n/4op nick | /tban #room /mub [mask] /dban\n/addidle #room 300 /unidle #room\n/addlamenick nick /lamenicklist /unlamenick nick\n/spam #a #b\n/who #room | /bantype normal|better|host|domain\n/bk nick reason | /kb /bki /kbi\n/tbk nick 60 | /tkb nick 60\n/modelock #room +nt | /tlock #room text\n/showlock /clearlock #room\n/addword #room text | /wordlist /unbanword #room text","/call /bless /usleep 100000 /shook msg Ada hello\n/pretend :Ada PRIVMSG #room :test\n/redirect nick whois target\n/alias hi {local x $0; if ($x) {msg $x Hi} {echo /hi nick}}\n/unless ($C == #room) {echo $C}\n/fe (a b) x {echo $x}\n/fec (abc) x {echo $x}\n/repeat 2 {echo $N}\n/for (local i 0,$i < 3,@ i++) {echo $i}\n/while /until /do /switch /break /continue /return","*** DEBUG ","*** SED ","*** DNS "})
internal.update({"activity","unread","end","home"})
internal.add("-clear")
internal.update({"igmask","rigmask","igtype","rigtype"})
internal.update({"uptime","isdisplaying","ajoinitem","banwords","getset","num_of_whowas",
    "nick_completion_type","auto_response","currchans","iscurchan","winnam","winlen","winsize",
    "d ","h ","m "," <none>","ON","OFF"})
internal.add("/list -yes | -min N -max N -public -topic -wide -users #mask*")
# Window commands and logo command syntax.
internal.update({"kill","new","new_hide","name","/window name","echo","notify","toggle",
    "/window notify on|off|toggle","/window notify on","/window notify off","/window pop",
    "stack","/window push","refresh","describe"," notify on"," notify off","back","goto",
    "refnum","/logo save <name>","/logo save "})
internal.update({"/cdcc save | load | minspeed KB/s [s]\n/cdcc channel #room | notice | plist | type public|notice | echo on|off\n/cdcc offer file [text] | list | doffer #N | describe #N text\n/cdcc on | off | stats | queue list | queue remove nick\n/ctcp nick CDCC LIST | /ctcp nick CDCC SEND #N\n/cdcc send nick #N | /dcc accept nick","functions","$N $C $* $0-2 $10 $~ $#* $@0\n$toupper($word(1 one two)) $tolower $strlen $ascii $chr\n$left $right $mid $rest $repeat $before $after $strip $index $rindex\n$numwords $leftw $rightw $midw $restw $revw $findw $remw $sort $uniq\n$isnumber $isalpha $isdigit $match $pattern $filter\n$onchannel($C) $numonchannel $chops $mychannels $ischannel $ischanop $ischanvoice $userhost","/help functions /call /bless /usleep 100000 /shook msg Ada hello\n/pretend :Ada PRIVMSG #room :test\n/redirect nick whois target\n/alias hi {local x $0; if ($x) {msg $x Hi} {echo /hi nick}}\n/unless ($C == #room) {echo $C}\n/fe (a b) x {echo $x}\n/fec (abc) x {echo $x}\n/repeat 2 {echo $N}\n/for (local i 0,$i < 3,@ i++) {echo $i}\n/while /until /do /switch /break /continue /return","/query nick"})
internal.update({"/digraph -add a b c | -remove a b | -clear | -reset\n/bind Q ENTER_DIGRAPH\n","enter_digraph","[-- MORE --] "})
internal.update({"/redirect nick whois|whowas|names|who|topic|list target | /redirect off"})
internal.update({"PREFIX=("," MODES="," CASEMAPPING="," CHANTYPES=","\n/names ","/16 /timer ","/12 /tban ","DCC TCP IPv4 | TLS OFF | /help cdcc\n/dcc party nick [off] | /clink nick | /ctoggle\n/cwho /cwhom /csay text /cmsg nick text /cboot nick\n/dcc close nick [chat|send|get]\n/dcc chat nick | /query =nick\n/dcc send nick file | /dcc get nick\n/dcc resume nick | /dcc accept nick | /dcc reject\n/dcc list [nick] | /dcc status | /dcc close\nSD /jacce/dcc-outbox/ /jacce/dcc-inbox/","/part ","/topic "})
internal.update({"DCC TCP IPv4 | TLS OFF | /help cdcc\n/dcc party nick [off] | /clink nick | /ctoggle\n/cwho /cwhom /csay text /cmsg nick text /cboot nick\n/dcc close nick [chat|send|get]\n/dcc chat nick | /query =nick\n/dcc send nick file | /dcc get nick\n/dcc rename nick file | /dcc resume nick\n/dcc accept nick | /dcc reject\n/dcc list [nick] | /dcc status | /dcc close\nSD /jacce/dcc-outbox/ /jacce/dcc-inbox/","/alias twice {@ function_return = $0 * 2}\n/echo $twice(21)\n/help functions /call /bless /usleep 100000 /shook msg Ada hello\n/pretend :Ada PRIVMSG #room :test\n/redirect nick whois target\n/alias hi {local x $0; if ($x) {msg $x Hi} {echo /hi nick}}\n/unless ($C == #room) {echo $C}\n/fe (a b) x {echo $x}\n/fec (abc) x {echo $x}\n/repeat 2 {echo $N}\n/for (local i 0,$i < 3,@ i++) {echo $i}\n/while /until /do /switch /break /continue /return"})
internal.update({"/mult Ada,Bob reason | /fk mask reason\n/kickidle /lk /mk /mb /mkb /mknu\n/review N | /review clear (60s)\n/mop /mdop /mvoice /mdvoice [#room] [mask]\n/4op nick | /tban #room /mub [mask] /dban\n/except /invex [#room] [-list | N | +mask | -mask]\n/addidle #room 300 /unidle #room\n/addlamenick nick /lamenicklist /unlamenick nick\n/spam #a #b\n/who #room | /bantype normal|better|host|domain\n/bk nick reason | /kb /bki /kbi\n/tbk nick 60 | /tkb nick 60\n/modelock #room +nt | /tlock #room text\n/showlock /clearlock #room\n/addword #room text | /wordlist /unbanword #room text"," -list"})
internal.update({"/scan [#room] [mask] | /u | /scano /scann /scanv /scani /scanf /scans\n/chops /nops /chanst /ostat /showidle /nwhois /nwhowas /wholeft\n/adduser /unuser /userlist [mask] [#room] /shit /unshit /shitlist\n/who #room | /names #room","/cdcc save | load | minspeed KB/s [s]\n/cdcc note #N text | timer 0-1440\n/cdcc channel #room | notice | plist | type public|notice | echo on|off\n/cdcc offer file [text] | list | doffer #N | describe #N text\n/cdcc on | off | stats | queue list | queue remove nick\n/ctcp nick CDCC LIST | QUEUE | HELP | /ctcp nick CDCC SEND #N\n/cdcc send nick #N | /dcc accept nick","DCC TCP IPv4 | TLS OFF | /help cdcc\n/dcc party nick [off] | /dcc bridge on|off | /clink nick | /ctoggle\n/cwho /cwhom /csay text /cmsg nick text /cboot nick\n/dcc close nick [chat|send|get]\n/dcc chat nick | /query =nick\n/dcc send nick file | /dcc get nick\n/dcc rename nick file | /dcc resume nick\n/dcc accept nick | /dcc reject\n/dcc list [nick] | /dcc status | /dcc close\nSD /jacce/dcc-outbox/ /jacce/dcc-inbox/","$N $C $* $0-2 $10 $~ $#* $@0\n$toupper($word(1 one two)) $tolower $strlen $ascii $chr\n$left $right $mid $rest $repeat $before $after $strip $index $rindex\n$numwords $leftw $rightw $midw $restw $revw $findw $remw $sort $uniq\n$jot $pad $center $reverse $strstr $insertw $common $diff\n$isnumber $isalpha $isdigit $match $pattern $filter\n$onchannel($C) $numonchannel $chops $mychannels $ischannel $ischanop $ischanvoice $userhost\n$ischanhalfop $isoper $isaway $isban $isuser"})
internal.update({"/cdcc save | load | minspeed KB/s [s]\n/cdcc note #N text | timer 0-1440\n/cdcc channel #room | notice | plist | type public|notice | echo on|off\n/cdcc offer file [text] | list | doffer #N | describe #N text\n/cdcc on | off | stats | queue list | queue remove nick\n/ctcp nick CDCC LIST | QUEUE | HELP | /ctcp nick CDCC SEND #N\n/cdcc send nick #N | /cdcc tsend nick #N | /dcc accept nick","DCC TCP IPv4 | TLS OFF | /help cdcc\n/dcc party nick [off] | /dcc bridge on|off | /clink nick | /ctoggle\n/cwho /cwhom /csay text /cmsg nick text /cboot nick\n/dcc close nick [chat|send|get]\n/dcc chat nick | /query =nick\n/dcc send nick file | /dcc get nick\n/dcc tsend nick file | /dcc tget nick\n/dcc rename nick file | /dcc resume nick\n/dcc accept nick | /dcc reject\n/dcc list [nick] | /dcc status | /dcc close\nSD /jacce/dcc-outbox/ /jacce/dcc-inbox/"})
internal.update({"/who ","/leave ","/history [#room] [N]"})
internal.update({"/bx pack ","secure ","/cdcc secure #N","/cdcc secure #N | unsecure #N\n/cdcc save | load | minspeed KB/s [s]\n/cdcc note #N text | timer 0-1440\n/cdcc channel #room | notice | plist | type public|notice | echo on|off\n/cdcc offer file [text] | list | doffer #N | describe #N text\n/cdcc on | off | stats | queue list | queue remove nick\n/ctcp nick CDCC LIST | QUEUE | HELP | /ctcp nick CDCC SEND #N\n/cdcc send nick #N | /cdcc tsend nick #N\n/cdcc resend nick #N | /cdcc tresend nick #N | /dcc accept nick","DCC TCP IPv4 | TLS OFF | /help cdcc\n/dcc party nick [off] | /dcc bridge on|off\n.act .who .whom .cmsg .quit | /clink nick | /ctoggle\n/cwho /cwhom /csay text /cmsg nick text /cboot nick\n/dcc close nick [chat|send|get]\n/dcc chat nick | /query =nick\n/dcc send nick file | /dcc get nick\n/dcc tsend nick file | /dcc tget nick\n/dcc resend nick file | /dcc reget nick\n/dcc tresend nick file | /dcc treget nick\n/dcc rename nick file | /dcc resume nick\n/dcc accept nick | /dcc reject\n/dcc list [nick] | /dcc status | /dcc close\nSD /jacce/dcc-outbox/ /jacce/dcc-inbox/","$N $C $* $0-2 $10 $~ $#* $@0\n$toupper($word(1 one two)) $tolower $strlen $ascii $chr\n$left $right $mid $rest $repeat $before $after $strip $index $rindex\n$numwords $leftw $rightw $midw $restw $revw $findw $remw $sort $uniq\n$jot $pad $center $reverse $strstr $insertw $common $diff\n$indextoword $chngw $notw $copattern $corpattern $rmatch\n$isnumber $isalpha $isdigit $match $pattern $filter\n$onchannel($C) $numonchannel $chops $mychannels $ischannel $ischanop $ischanvoice $userhost\n$ischanhalfop $isoper $isaway $isban $isuser","/hubs /connect /nick /rooms /join /part /next /prev /close\n/msg /notice /query /me /clear /list /who /names /topic /history /whois /ping\n/help hub /mode /op /deop /voice /devoice /kick /ban /invite\n/coda /coda forza /coda svuota /logo /quit /exit /bye /disconnect","/coda svuota ("})
internal.update({"request ","request","SEND","SEND","TSEND","RESEND","TRESEND","RESUME","/cdcc request nick #N [SEND]"," :\u0001CDCC ","CDCC > "," | IRC / CTCP","/cdcc secure #N | unsecure #N\n/cdcc request nick #N [SEND|TSEND|RESEND|TRESEND]\n/cdcc save | load | minspeed KB/s [s]\n/cdcc note #N text | timer 0-1440\n/cdcc channel #room | notice | plist | type public|notice | echo on|off\n/cdcc offer file [text] | list | doffer #N | describe #N text\n/cdcc on | off | stats | queue list | queue remove nick\n/ctcp nick CDCC LIST | QUEUE | HELP | /ctcp nick CDCC SEND #N\n/cdcc send nick #N | /cdcc tsend nick #N\n/cdcc resend nick #N | /cdcc tresend nick #N | /dcc accept nick"})
internal.update({"servernum","servername","serverport","isconnected","isaway","isconnected","isconnected","isaway","servername","myservers","winrefs","winrefs","myservers","winrefs","istimer","timerexists","isignored","winnum","winserv","winvisible","winchan","chanwin","chanwindow","querywin","chanwin","chanwindow","querywin","querywin","winserv","winvisible","winchan","winchan","winvisible","/whox","WHO "," %tcuhsnfar,427","/scan [#room] [mask] | /u | /scano /scann /scanv /scani /scanf /scans\n/chops /nops /chanst /ostat /showidle /nwhois /nwhowas /wholeft\n/adduser /unuser /userlist [mask] [#room] /shit /unshit /shitlist\n/who #room | /whox #room | /names #room","DCC TCP IPv4 | TLS OFF | /help cdcc\n/dcc party nick [off] | /dcc bridge on|off (2-4)\n.act .who .whom .cmsg .quit | /clink nick | /ctoggle\n/cwho /cwhom /csay text /cmsg nick text /cboot nick\n/dcc close nick [chat|send|get]\n/dcc chat nick | /query =nick\n/dcc send nick file | /dcc get nick\n/dcc tsend nick file | /dcc tget nick\n/dcc resend nick file | /dcc reget nick\n/dcc tresend nick file | /dcc treget nick\n/dcc rename nick file | /dcc resume nick\n/dcc accept nick | /dcc reject\n/dcc list [nick] | /dcc status | /dcc close\nSD /jacce/dcc-outbox/ /jacce/dcc-inbox/","$N $C $* $0-2 $10 $~ $#* $@0\n$toupper($word(1 one two)) $tolower $strlen $ascii $chr\n$left $right $mid $rest $repeat $before $after $strip $index $rindex\n$numwords $leftw $rightw $midw $restw $revw $findw $remw $sort $uniq\n$jot $pad $center $reverse $strstr $insertw $common $diff\n$setitem $getitem $igetitem $delitem $delarray $numitems $listarray $numarrays $getarrays\n$finditem $ifinditem $ifindfirst $indextoitem $itemtoindex\n$matchitem $rmatchitem $getmatches $getrmatches $igetmatches $igetrmatches $gettmatch\n$indextoword $chngw $notw $copattern $corpattern $rmatch\n$isnumber $isalpha $isdigit $match $pattern $filter\n$onchannel($C) $numonchannel $chops $mychannels $ischannel $ischanop $ischanvoice $userhost\n$servernum $servername $serverport $isconnected $myservers $istimer $timerexists\n$winrefs $winnum $winserv $winchan $winvisible $chanwin $querywin\n$chanmode $topic $banonchannel $isvoice $isignored $bmatch $gethost\n$ishalfop $account $channelnicks $nochops $channels\n$split $chop $beforew $tow $afterw $fromw $rpattern $rfilter\n$ischanhalfop $isoper $isaway $isban $isuser"})
internal.update({"/window ","/hubs","/rooms","/replies","/server ","/connect ","/wc","/me","[1] /hubs /connect /nick /rooms /join /window /query /help","/dcc","/dcc ","/chat","/dc","chat ","msg ","*** DCC ","/timer","/queue","/history","/uptime","/umode","/mode "," /names /who /whois /whowas /window /next /prev /time /list /help /version /motd /uptime /chathistory /notify /query /ping /ver /ison ","/hop","/cycle","/channel","/reconnect","save","save ","random","auto","none","list","/logo list","bx:","[Act: ","next","prev","/assign","/unassign","/echo","/server","/connect","/disconnect","/alias","/unalias","/ignore","/unignore","/lastlog","/reply","/r","/next","/prev","abcdefghijklmnopqrstuvwxyz0123456789_"})
internal.update({"/part","join","exit","bye","queue","force","hub","mod","server",
                 "/list  /who  /names  /whois  /history  /ping  /stats\n/op  /deop  /voice  /devoice  /mode  /kick  /ban  /invite  /topic\n/register  /unregister  /kline"})
internal.update({"Colten Edwards (panasync)\nKevin Easton (caf)","BitchX","BitchR","bitchr","bitchx","coda","forza","svuota","/coda ","/coda forza  /coda svuota","[/coda ","window","win","wc","close","query","topic","history","/history ","/topic #","/msg ",
                 "/clear","/window","/window N","/close","/query","/join","/j","/msg","/q","/m",
                 "*** BitchX  /help\n","IRC / TLS","SASL PLAIN","Server PASS","logo",
                 "[ /msg "," ]  /close","BitchR  /window N  /close  /query nick  /history  /whois  /mode  /op  /voice  /kick  /ban  /invite  /clear  /logo  /coda  /quit"})
# Persistent identifiers, paths, format strings, protocol and brand labels.
internal.update({"PG01","REC","REC  %02u:%02u","%H:%M %d/%m/%y","public","BitchX · ","\nHub ","\nHub · ","\nRRC ","\nLXMF ","\nLXMF · ","CallOptions.inc","%02u:%02u:%02u",".au","INT","int:/Voice","int:/Voice/","rss_period"})
internal.update({"calc_mode","note_drive","ssh_port"}) # Numeric preferences in jacce_apps
extra=[root/'src/ui/apps/CallOptions.inc',root/'src/ui/apps/CallArchive.h',root/'src/ui/apps/VoiceChoice.h',root/'src/usbnet/UsbStorage.cpp',root/'src/ui/Help.h',root/'src/ui/apps/MeshOptions.h',root/'src/boards/tdeckmax/app/FirmwareBackend.cpp',root/'src/boards/tdeckmax/main.cpp',root/'src/boards/tdeckmax/app/RrcConsole.cpp',root/'src/motion/MotionPolicy.h']
# Exact instrument labels and printf units used in the energy diagnostic
# readout. Keep these out of the global list so other UI text is still checked.
meter_literals={
 'SX1262 BUSY','HIGH','LOW','LTE / AT','%s%u.%u','LTE / AT (RAM)','%u.%u%%',
 '%lus / %lums','RAM / MAX','%lums / %ldmA','MAX CPU / BQ','%lu / %lu',
 'BQ SLEEP','%lums / %lums','CPU ms','RAM','RAM LTE','DTR + RI ms','DTR >20s ms',
 'PM %s ms','TOTAL','RTC timer','RTC GPIO','RTC +','RTC ?','RTC skip','RTC mix',
 'GPIO21 IMU','GPIO15 KB','GPIO12 TP','GPIO7 RI','GPIO5 LoRa','GPIO0','GPIO ?',
 'T UI','T Mesh','T KB','T LTE','KB poll','IMU FIFO','EPD','EPD ms','UI 5ms',
 'UI idle','Mesh','RTC UI','RTC Mesh','RTC KB','RTC LTE','RTC RTOS ?','RTC RTOS +',
 'RTC sub-ms','RTC UI x1','RTC Mesh x1','RTC KB x1','RTC LTE x1',
}
unclassified=[];missing=[];count=0
for p in files+extra:
 s=p.read_text(encoding='utf-8');ms=list(token.finditer(s));i=0
 meter=re.search(r'\bvoid buildBatteryLife\(.*?void buildEnergyDetails\(.*?\n    }',s,re.S) if p.name=='Settings.cpp' else None
 while i<len(ms):
  m=ms[i]
  if not literal(m.group()):i+=1;continue
  j=i+1
  while j<len(ms) and literal(ms[j].group()) and not s[ms[j-1].end():ms[j].start()].strip():j+=1
  k=''.join(value(t.group()) for t in ms[i:j])
  before=s[max(0,m.start()-20):m.start()]
  wrapped=bool(re.search(r'\bTR\(\s*$',before))
  line=s.count('\n',0,m.start())+1
  if wrapped:
   count+=1
   if k not in d:missing.append((str(p.relative_to(root)),line,k))
  elif p in files and re.search(r'[A-Za-z]',k) and len(k.strip())>1:
   # Validate every command in a packed IRC list independently.
   if re.search(r'\bjacce::irc::oneOf\([\w.]+,\s*$',s[max(0,m.start()-64):m.start()]):
    items=k.split('\0')
    if len(items)<3 or items[-1] or not all(items[:-1]):raise ValueError((p,line,k))
    for item in items[:-1]:
     if re.search(r'[A-Za-z]',item) and len(item.strip())>1 and item not in d and item not in internal:
      unclassified.append((str(p.relative_to(root)),line,item))
   elif p.name=='Nearby.cpp' and k=='3 ESP-NOW' and before.endswith('(shell::model(),'):
    # Stable draft key: numeric archive channel followed by the protocol name.
    pass
   elif p.name=='Widgets.cpp' and k in {'ABC','DEF','GHI','JKL','MNO','PQRS','TUV','WXYZ'}:
    # Fixed legends on telephone keys in every supported language.
    pass
   elif meter and meter.start() <= m.start() < meter.end() and k in meter_literals:
    pass
   elif not (k in d or k in internal or re.fullmatch(r'[\w/.-]+\.(?:h|hpp)',k)):
    unclassified.append((str(p.relative_to(root)),line,k))
  i=j
for p,n,k in missing+unclassified:print(f'{p}:{n}: {k!r}')
if missing or unclassified:raise SystemExit(f'{len(missing)} missing TR keys, {len(unclassified)} unclassified literals')
print(f'PASS: {count} literal translation call sites; UI literals classified')
