package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"reflect"
	"strings"
	"testing"
)

func TestBattleSubstitute(t *testing.T) {
	q, l := skillAttackFixture(t, 2505, "AN:5 AM:3")
	l.State.BaseBaseImageNumber = 0x111
	l.State.Vital, l.State.Magic = 10000, 10000
	if err := l.Recalculate(q.data, nil); err != nil {
		t.Fatal(err)
	}
	before := l.Status
	target := &character.Login{State: character.State{WhichType: 1, Level: 70, Str: 10000, HP: 100, BaseBaseImageNumber: 0x222}, Status: character.Status{LevelLimit: 70}}
	flat, percent := &character.Item{Enabled: true}, &character.Item{Enabled: true}
	flat.Fields[65], flat.Fields[18], flat.Fields[27] = 10, 20, 200
	percent.Fields[65], percent.Fields[18], percent.Fields[17] = 10, 50, 1
	target.Items = []*character.Item{flat, percent}
	if _, code := q.Insert(0, 1, BattleActor{Number: 3, Player: target}); code != 0 {
		t.Fatal(code)
	}
	a := &q.Entry(1).Actor
	a.Commands[0].Target = 1
	q.notices.Recalculate = func(a *BattleActor) bool { return a.Player.Recalculate(q.data, nil) == nil }
	if !q.substitute(0, a) || a.copyTurns != 3 || l.State.ForcePoint != 43 || string(q.Output) != "SKL|s64|f7|i49|l1E|pFFFFFFFF|a0|d1|222|FF|" {
		t.Fatal(a.copyTurns, l.State.ForcePoint, string(q.Output))
	}
	const attack = 20 + 10000*2/100 + 20*150/100
	if l.Status.Values[0] != before.Values[0] || l.Status.Values[1] != before.Values[1] || l.Status.Values[2] != attack || l.Status.Attributes[1] != 10000 || l.State.BaseImageNumber != 0x111 {
		t.Fatal(l.Status, before)
	}
	if !q.substitute(0, a) || l.State.ForcePoint != 43 {
		t.Fatal("duplicate")
	}
	for i := 2; i >= 0; i-- {
		if !q.tickSubstitute(a) || int(a.copyTurns) != i {
			t.Fatal(a.copyTurns)
		}
	}
	if !reflect.DeepEqual(l.Status, before) || !strings.HasSuffix(string(q.Output), "SKL|s66BC|f0|i49|l1E|pFFFFFFFF|a0|dFFFFFFFF|111|FF|") {
		t.Fatal(l.Status, string(q.Output))
	}
	target.State.Level = 100
	if !q.substitute(0, a) || a.copyTurns != 2 || !q.physicalDeath(q.Entry(1), a, 0) || a.copyTurns != 0 || !reflect.DeepEqual(l.Status, before) || l.BattleImage() != 0x111 {
		t.Fatal("death cleanup", a.copyTurns, l.Status)
	}
}
