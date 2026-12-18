package character

import (
	"testing"
	"time"
)

func TestDailyBoundary(t *testing.T) {
	at := time.Date(2026, 12, 18, 0, 0, 0, 0, time.FixedZone("server", 8*3600))
	s := State{WhichType: 1, OtherFlags: 4, FeverResetTime: int32(at.Unix() - 60)}
	clock := NewTimers(nil)
	s.InitializeFame(int32(at.Unix()))
	if clock.Daily(&s, at) != 0 || clock.Daily(&s, at.Add(6*time.Hour-time.Second)) != 0 {
		t.Fatal("early credit")
	}
	at = at.Add(6 * time.Hour)
	if clock.Daily(&s, at) != 1 || clock.Daily(&s, at) != 0 || s.FeverHaveTime != 3600 || s.FameGetValue != 800 || s.OtherFlags != 1 {
		t.Fatal("daily")
	}
	if clock.Daily(&s, at.Add(8*24*time.Hour)) != 9 || s.FeverHaveTime != 21600 || s.FameGetValue != 4800 {
		t.Fatal("C inclusive boundary")
	}
}
func TestFeverTimers(t *testing.T) {
	s := State{WhichType: 1, FeverHaveTime: 100, Fame: 100005, FameAutoDownTime: 100}
	clock := NewTimers(nil)
	if !clock.Active(&s, 100, true) {
		t.Fatal()
	}
	if ok, e := clock.Consume(&s, 110, 30); !ok || e != nil || clock.Fever != 170 {
		t.Fatal()
	}
	if !clock.Stop(&s, 120) || s.FeverHaveTime != 50 || s.DataFlags1&feverFlag != 0 || clock.Stop(&s, 130) {
		t.Fatal()
	}
	clock.Active(&s, 140, true)
	if clock.Active(&s, 190, true) || s.FeverHaveTime != 0 {
		t.Fatal()
	}
	s.FeverHaveTime = 40
	clock.Active(&s, 200, true)
	if ok, e := clock.Consume(&s, 200, 40); ok || e != nil || clock.Fever != 0 {
		t.Fatal()
	}
	s.FeverHaveTime = 100
	clock.Active(&s, 14500, true)
	clock.Eat = 14570
	clock.Logout(&s, 14520)
	if s.EatTime != 50 || s.Fame != 100001 || s.FameAutoDownTime != 21700 || s.FeverHaveTime != 80 || s.DataFlags1&feverFlag == 0 || clock.Fever != 0 {
		t.Fatal()
	}
}
func TestLoginLuckOrder(t *testing.T) {
	l := Login{Pets: map[int]*Pet{4: {}, 0: {}}}
	rolls := []uint32{0, 1, 0xffffffff, 1<<31 | 1}
	roll := func() uint32 { v := rolls[0]; rolls = rolls[1:]; return v }
	if l.UpdateLuck(1700000000, roll) != nil || l.UpdateLuck(1700000000, nil) != nil || l.Pets[0].Fields[16] != 5 || l.Pets[4].Fields[16] != 1 || l.State.Luck != 2 {
		t.Fatal()
	}
}
