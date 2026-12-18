package record

import (
	"strings"
	"testing"
)

func TestRecords(t *testing.T) {
	for _, decode := range []func(string) string{ProfileMail, GuildName, PetName, PetMailName} {
		if decode("a\\n\\c\\z\\y\\q\\") != "a\n,|\\" || decode("") != "" {
			t.Fatal("escape")
		}
	}
	s := strings.Repeat("中", 11)
	if len(PetName(s)) != 30 || len(GuildName(s)) != 30 || len(PetMailName(s)) != 30 || len(ProfileMail(s)) != 33 {
		t.Fatal("capacity")
	}
	v, ok := PetBackup(strings.Repeat(",", 31))
	if !ok || len(v) != 62 || PetName(v) != strings.Repeat(",", 31) {
		t.Fatal("backup")
	}
	if _, ok := PetBackup(strings.Repeat("a", 32)); ok {
		t.Fatal("overflow")
	}
}
func TestNumbers(t *testing.T) {
	c := NewCursor(" +2147483647 -1 4x")
	if v, ok := c.GM(false); !ok || v != 2147483647 {
		t.Fatal(v)
	}
	if v, ok := c.GM(true); !ok || v != -1 {
		t.Fatal(v)
	}
	if _, ok := c.GM(false); ok || c.rest != " 4x" {
		t.Fatal(c)
	}
	c = NewCursor("2147483648x")
	if _, ok := c.Shop(); ok {
		t.Fatal("overflow")
	}
	if v, ok := c.Event(); !ok || v != -2147483648 || c.rest != "x" {
		t.Fatal(c)
	}
	c = NewCursor(" -12x|0x10||")
	for _, want := range []int32{-1, 0, 0, 0} {
		if v, ok := c.Trade(4); !ok || v != want {
			t.Fatal(v, c)
		}
	}
	if _, ok := c.Trade(4); ok {
		t.Fatal("extra field")
	}
}
