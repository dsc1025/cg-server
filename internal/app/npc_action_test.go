package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/storage"
	"strings"
	"testing"
)

func TestEventParameters(t *testing.T) {
	r, run, _ := scriptFixture(t)
	l := &r.v.login
	l.Pets = map[int]*character.Pet{0: {}}
	l.Pets[0].Fields[0] = 3
	l.Pets[0].Fields[22] = 6
	l.Items[8].Fields[39] = 6
	l.State.Poison = 6
	for _, kind := range []string{"player", "pet", "item"} {
		if !r.setField(kind, "poison,10*=2") {
			t.Fatal(kind)
		}
		if pass, ok := r.condition("get"+kind+"poison,==10", false); !pass || !ok {
			t.Fatal(kind, pass, ok)
		}
		if !r.setField(kind, "poison/=30") {
			t.Fatal(kind)
		}
		if pass, ok := r.condition("get"+kind+"poison==3", false); !pass || !ok {
			t.Fatal(kind, pass, ok)
		}
		if r.setField(kind, "poison,9/=0") || r.setField(kind, "bad=1") {
			t.Fatal(kind)
		}
	}
	if len(eventPlayerFields) != 263 || len(eventItemFields) != 76 {
		t.Fatal("field count")
	}
	for _, key := range eventPlayerFields {
		if _, ok := fieldNumber(r.field("player", key)); !ok {
			t.Fatal("unmapped", key)
		}
	}
	r.itemRoll = func(lo, hi int) int { return hi }
	for expr, want := range map[string]int32{",0=4": 3, "+=2147483647": -2147483647, ",8/=2": 1, "/=20": 10, "-=4": -2} {
		if got, ok := r.compute(2, expr); !ok || got != want {
			t.Fatal(expr, got)
		}
	}
	l.Pets = nil
	l.Items[8] = nil
	for _, instruction := range []string{"setparameter1=2", "setplayerbad=1", "setpethp=5", "setitemcost=2", "setplayergold/=1"} {
		run("block\n" + instruction + "\naddgold20")
		if l.State.Gold != 0 {
			t.Fatal(instruction)
		}
	}
	for _, condition := range []string{"getplayerbad==1", "getplayergold=0", "getpethp==1", "getitemcost==2"} {
		if got := run("block " + condition + "\nendwindow \"bad\"\nblock\nendwindow \"fallback\""); !strings.Contains(got, "fallback") {
			t.Fatal(condition, got)
		}
	}
}

func TestEventActions(t *testing.T) {
	r, run, _ := scriptFixture(t)
	l := &r.v.login
	l.Status.Values[0], l.Status.Values[1] = 100, 70
	l.State.HP, l.State.ForcePoint = 10, 11
	r.cfg.data.Crafting.RecipeIndex = map[int32]int{20: 0}
	r.cfg.data.Crafting.Recipes = []resource.Recipe{{Name: "药"}}
	out := run("block\nSetLP+100\nSetFP-20\nPlay_SE 1,2,3\nChangePal5\nSetAction4\nGiveRecipe20")
	if l.State.HP != 100 || l.State.ForcePoint != 1 || !strings.Contains(out, Numbers("murD", 1, 2, 3)+Numbers("bJg", 5, 1)) || !knowsRecipe(&l.State, 20) {
		t.Fatal(out)
	}
	run("block\nSetLevel+3")
	if l.State.Level != 13 {
		t.Fatal("level")
	}
	run("block\nWarp 0,2,40,33")
	if cell(r.p).Floor != 2 || cell(r.p).Y != 33 {
		t.Fatal("warp")
	}
}

func TestEventRewardReload(t *testing.T) {
	r, run, reply := scriptFixture(t)
	r.itemRoll = func(lo, hi int) int { return lo }
	r.cfg.data.Items = &resource.Items{Templates: []resource.Template{{Fields: [79]int32{0: 100, 10: 4}}}, Index: map[int32]int{100: 0}}
	v := r.v
	v.login.Bank = map[int]*character.Item{}
	v.login.Pets, v.login.BankPets = map[int]*character.Pet{}, map[int]*character.Pet{}
	v.bundle.Main[265] = storage.Cell{Text: "a", Valid: true}
	v.bundle.Main[49] = storage.Cell{Text: "1", Valid: true}
	source := `block EndEvent31==0
Window "reward",Yes,No
Window_Yes
KillItem 123,2
GiveLeak1Item (100%1$3,101%1$1)
GiveStackItem 100,2
EndEvent31=1
NowEvent1023=1
GlobalFlag511=1
TGlobalFlag255=1
LocalFlag256=1
LocalCount1=127
LocalCount1+=1
GlobalTimerA=20
SetVisitor+1
AddGold 5
EndBlock`
	run(source)
	reply(4, "")
	reply(4, "")
	if v.login.Items[8] == nil || v.login.Items[8].Fields[9] != 4 || v.login.Items[9] == nil || v.login.Items[9].Fields[9] != 1 || v.login.State.Gold != 5 {
		t.Fatal("reward", v.login.State.Gold)
	}
	if ok, valid := r.condition("localflag256==1&&localcount1==-128&&tglobalflag255==1&&visitor==1&&globaltimera==19", true); !ok || !valid {
		t.Fatal("variables", v.vars)
	}
	if r.killItems(100, 6, 1, false) || v.login.Items[8].Fields[9] != 4 {
		t.Fatal("insufficient")
	}
	snap, err := v.bundle.LoginSnapshot(v.lock.Key, &v.login, v.login.State, [5]int32{})
	if err != nil {
		t.Fatal(err)
	}
	selected := storage.Selected{Lock: v.lock, Bundle: snap.Copy(), Limits: storage.Limits{Skills: 15, Bag: 28, BankItems: 20, BankPets: 5}}
	reloaded, err := selected.DecodeLogin()
	if err != nil {
		t.Fatal(err)
	}
	v.login, v.vars, v.dialogue = *reloaded, eventVariables{}, npcDialogue{}
	if ok, valid := r.condition("endevent31==1&&nowevent1023==1&&globalflag511==1&&tglobalflag255==0&&item100==5", true); !ok || !valid {
		t.Fatal("saved flags/items")
	}
	if run(source) != "" || reply(4, "") != "" || v.login.State.Gold != 5 {
		t.Fatal("repeated reward")
	}
}
