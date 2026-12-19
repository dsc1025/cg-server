package app

import (
	"strings"
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
)

func TestGMWear(t *testing.T) {
	s, _, send := gmFixture(t)
	if got := send("[setdowndur 3 -4 20 25]"); got != textPacket("Zd", "Wear: 20.000% (-3), 10.000% (-4), 0.100% (20%), 0.001% (25%).") {
		t.Fatal(got)
	}
	if got := send("[setdowndurper 0 0 1 99999]"); got != textPacket("Zd", "Wear: 0.000% (-3), 0.000% (-4), 0.001% (20%), 99.999% (25%).") {
		t.Fatal(got)
	}
	before := s.wear
	for _, cmd := range []string{"setdowndur 1 1 101 0", "setdowndur 1 1 0 -1", "setdowndurper 0 0 1 100000", "setdowndurper -1 1 1 1", "setdowndur 1 1 1", "setdowndur 1 1 1 1 1", "setdowndur 2147483648 0 0 0"} {
		if got := send("[" + cmd + "]"); got != textPacket("Zd", "GM command failed: invalid wear parameters.") || s.wear != before {
			t.Fatal(cmd, got)
		}
	}
}

func TestGMItemField(t *testing.T) {
	s, v, send := gmFixture(t)
	for _, tc := range [][2]string{
		{"setleaklv 8 0", "Item identified: 0."},
		{"setallleaklv", "Newly identified items: 1."},
		{"setallleaklv", "Newly identified items: 0."},
		{"setleaklv 8 -1", "Item identified: 1."},
		{"setdur 8 100", "Item durability: 2."},
		{"setdur 8 -7", "Item durability: -7."},
	} {
		got := send("[" + tc[0] + "]")
		view := inventoryView{s.cfg, &v.login, 100}
		if got != view.slots(0, 8)+textPacket("Zd", tc[1]) {
			t.Fatal(tc, got)
		}
	}
	for _, cmd := range []string{"setdur 9 1", "setdur 8 2147483648", "setdur 28 1", "setleaklv -1 0", "setallleaklv 1"} {
		if !strings.Contains(send("["+cmd+"]"), "failed") {
			t.Fatal(cmd)
		}
	}
	if v.login.Items[8].Fields[65] != -7 || v.login.Items[8].Fields[63] != 1 {
		t.Fatal("fields")
	}
	if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
		l.Items = append(l.Items, make([]*character.Item, 20)...)
		l.State.ItemLimit = 48
		l.Items[28], l.Items[8] = l.Items[8], nil
		return true
	}) {
		t.Fatal("extended bag")
	}
	if got := send("[setdur 28 1]"); got != textPacket("Zd", "Item durability: 1.") || v.login.Items[28].Fields[65] != 1 {
		t.Fatal(got)
	}
}

func TestGMSortItems(t *testing.T) {
	s, v, send := gmFixture(t)
	if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
		l.Items[17], l.Items[8] = l.Items[8], nil
		return true
	}) {
		t.Fatal("move")
	}
	got := send("[sortitem]")
	if strings.Count(got, "rU ") != 20 || !strings.HasSuffix(got, textPacket("Zd", "Itembox Sort OK")) || v.login.Items[8] == nil || v.login.Items[17] != nil {
		t.Fatal(got)
	}
	if !strings.Contains(send("[setdur 8 1]"), "durability") {
		t.Fatal("ownership")
	}
}
