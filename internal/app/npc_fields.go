package app

import (
	"github.com/dsc1025/cg-server/internal/storage"
	"slices"
	"strings"
)

var eventPlayerFields = strings.Fields(`whichtype baseimagenumber basebaseimagenumber mapid floor x y dir
lv hp forcepoint vital str tough quick magic
luck tribe attribearth attribwater attribfire attribwind poison sleep
stone drunk confusion amnesia critical counter hitrate avoid
itemlimit haveskilllimit deadcount damagecount killpetcount lasttimesetluck injury walkinterval
loopinterval exp leveluppoint imagetype namecolor allocpoint eattime thankflower
dataplacenumber registnumber job jobrank jobancestry faceimagenumber gold crystal
poolgold stamina dex intelligence charm fame equiptitle savepoint
defaultpet chatvolume helppoint logincount talkcount getpetcount sendmailcount mergeitemcount
walkcount deadpetcount resurrectpetcount healpetcount capturecount otherflg famegetvalue famegettime
fameautodowntime sicklevel renewalflg endevent1 endevent2 endevent3 endevent4 endevent5
endevent6 endevent7 endevent8 endevent9 endevent10 endevent11 endevent12 endevent13
endevent14 endevent15 endevent16 endevent17 endevent18 endevent19 endevent20 endevent21
endevent22 endevent23 endevent24 endevent25 endevent26 endevent27 endevent28 endevent29
endevent30 endevent31 endevent32 nowevent1 nowevent2 nowevent3 nowevent4 nowevent5
nowevent6 nowevent7 nowevent8 nowevent9 nowevent10 nowevent11 nowevent12 nowevent13
nowevent14 nowevent15 nowevent16 nowevent17 nowevent18 nowevent19 nowevent20 nowevent21
nowevent22 nowevent23 nowevent24 nowevent25 nowevent26 nowevent27 nowevent28 nowevent29
nowevent30 nowevent31 nowevent32 recipe1 recipe2 recipe3 recipe4 recipe5
recipe6 recipe7 recipe8 recipe9 recipe10 recipe11 recipe12 recipe13
recipe14 recipe15 recipe16 recipe17 recipe18 recipe19 recipe20 recipe21
recipe22 recipe23 recipe24 recipe25 recipe26 recipe27 recipe28 recipe29
recipe30 recipe31 recipe32 recipe33 recipe34 recipe35 recipe36 recipe37
recipe38 recipe39 recipe40 recipe41 recipe42 recipe43 recipe44 recipe45
recipe46 recipe47 recipe48 recipe49 recipe50 recipe51 recipe52 recipe53
recipe54 recipe55 recipe56 recipe57 recipe58 recipe59 recipe60 recipe61
recipe62 recipe63 recipe64 album1 album2 album3 album4 album5
album6 album7 album8 album9 album10 album11 album12 album13
album14 album15 album16 album17 album18 album19 album20 album21
album22 album23 album24 album25 album26 album27 album28 album29
album30 album31 album32 maxpoolpethavelimit maxpoolitemhavelimit duelpoint popupnamecolor position
debugger dungeonclr1 dungeonclr2 dungeonclr3 lastsavetime rankdownflg penalty loginpoint
feverresettime feverhavetime houseid houselimit timeoutdungeonid timeoutservernumber originalimagenumber`)

var eventItemFields = strings.Fields(`id baseimagenumber cost type otherflg equipbothhand ableusefield ableusebattle
target remain maxremain level basefailedprob maxdurability attacknum_min attacknum_max
ableeffectbetweenhave modifymodflg modifyattack modifydefence modifyagility modifymagic modifyrecovery modifycritical
modifycounter modifyhitrate modifyavoid modifyhp modifyforcepoint modifyluck modifycharisma modifycharm
modifyattrib modifyattrib2 modifyattribvalue modifyattribvalue2 modifystamina modifydex modifyintelligence poison
sleep stone drunk confusion amnesia specialeffect specialeffectvalue specialeffectvalue2
material_weapon material_armour material_accessory useaction dropatlogout vanishatdrop canpetmail rss
cansell explanation1 explanation2 leakedprob rare_flg inbox_flg puttime leaklevel
mergeflg durability sellunit createtime var1 var2 var3 var4
adm housex housey monsterattrib`)

func (r *eventRun) field(kind, name string) any {
	l := &r.v.login
	switch kind {
	case "player":
		return storage.PlayerInteger(&l.State, slices.Index(eventPlayerFields, name))
	case "pet":
		if pet := l.Pets[0]; pet != nil {
			if i := slices.Index(eventPlayerFields[:48], name); i >= 0 {
				return &pet.Fields[i]
			}
		} else {
			r.out.WriteString(textPacket("Zd", r.cfg.messages[565]))
		}
	case "item":
		if len(l.Items) > 8 && l.Items[8] != nil {
			if i := slices.Index(eventItemFields, name); i >= 0 {
				return &l.Items[8].Fields[i]
			}
		} else {
			r.out.WriteString(textPacket("Zd", r.cfg.messages[568]))
		}
	}
	return nil
}

func fieldNumber(target any) (int32, bool) {
	switch ptr := target.(type) {
	case *int32:
		return *ptr, true
	case *int8:
		return int32(*ptr), true
	}
	return 0, false
}
