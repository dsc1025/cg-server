package game

import "testing"

func TestBattleFieldDuration(t *testing.T) {
	q, l := skillAttackFixture(t, 58, "SK:88 AN:1 AR:25")
	if !q.fieldSkill(0) || q.MagicDuration != 2 || q.MagicFlags != 16 || q.FieldRate != 25 || l.State.ForcePoint != 43 || string(q.Output) != "SKL|s64|f7|i49|l1E|pFFFFFFFF|0|a0|0|" {
		t.Fatal(q.MagicDuration, q.MagicFlags, q.FieldRate, string(q.Output))
	}
	q.Scene(q.data, 0, true)
	if q.MagicDuration != 2 {
		t.Fatal("watch")
	}
	q.Scene(q.data, 0, false)
	if !q.fieldSkill(0) || l.State.ForcePoint != 43 || q.MagicDuration != 1 {
		t.Fatal("blocked field", l.State.ForcePoint)
	}
	q.AtPosition(0).Actor.Commands[0].Action = 59
	if !q.fieldSkill(0) || l.State.ForcePoint != 36 {
		t.Fatal("blocked reverse", l.State.ForcePoint)
	}
	q.Scene(q.data, 0, false)
	if q.MagicDuration != 0 || q.MagicFlags != 0 {
		t.Fatal("expiry")
	}
}
func TestBattleReverseCaster(t *testing.T) {
	q, _ := skillAttackFixture(t, 59, "SR:100 AN:2")
	q.selection = func() uint32 { return 1 }
	e := q.AtPosition(0)
	var messages []int32
	q.notices.Reverse = func(id int32, name string) { messages = append(messages, id) }
	if !q.fieldSkill(0) || e.Actor.ActionFlags&4 == 0 || e.Fields[72] != 2 || q.AtPosition(10).Fields[72] != 0 {
		t.Fatal(e.Fields[72])
	}
	if !q.fieldSkill(0) || e.Actor.ActionFlags&4 != 0 || e.Fields[72] != 0 || len(messages) != 2 || messages[0] != 721 || messages[1] != 722 {
		t.Fatal(e.Fields[72], messages)
	}
}
func TestBattleFactorExpiry(t *testing.T) {
	q, _ := skillAttackFixture(t, 66, "P1:100 O1:4 A1:6 N1:1 N3:25")
	q.AtPosition(0).Fields[44] = 1
	if err := q.ExecuteTurn(123, q.data, ReadBattleRules(nil)); err != nil {
		t.Fatal(err)
	}
	if q.AtPosition(0).Fields[44] != 1 || q.AtPosition(10).Fields[44] != 0 || string(q.Transcript) != "M|SKL|s64|f7|i49|l1E|pFFFFFFFF|0|6|a0|A|FF|PDN|A|" {
		t.Fatal(string(q.Transcript), q.AtPosition(10).Fields[44])
	}
}
