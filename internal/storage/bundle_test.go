package storage

import (
	"github.com/dsc1025/cg-server/internal/character"
	"testing"
)

func TestFreeze(t *testing.T) {
	k := character.Key{Account: "a", Registration: 1}
	rows := Rows{{{"old", true}}}
	b := Bundle{Skills: rows, Items: rows, Contacts: rows, Pets: rows}
	b.Main[265] = Cell{"a", true}
	b.Main[49] = Cell{"1", true}
	s, _ := b.Main.Decode()
	s.Crystal = 77
	s.Gold = 22
	s.HouseID = 42
	s.EndEvents[31] = 11
	s.X = 9
	s.Y = 10
	s.Floor = 19
	s.GlobalFlags[15] = 1 << 31
	snap, e := b.Freeze(k, s)
	if e != nil {
		t.Fatal(e)
	}
	rows[0][0].Text = "new"
	b.Main[49] = Cell{}
	snap.Copy().Items[0][0] = Cell{}
	c := snap.Copy()
	state, e := c.Main.Decode()
	if e != nil || state != s || c.Main[55].Text != "77" {
		t.Fatal(e)
	}
	for _, set := range []Rows{c.Skills, c.Contacts, c.Items, c.Pets} {
		if set[0][0].Text != "old" {
			t.Fatal("alias")
		}
	}
}
