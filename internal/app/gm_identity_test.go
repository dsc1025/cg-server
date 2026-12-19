package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"strings"
	"testing"
)

func TestGMPersonalTitles(t *testing.T) {
	s, v, send := gmFixture(t)
	l := &v.login
	for i := range l.Titles {
		l.SetTitleSlot(i, character.Title{ID: -1, Maker: -1})
	}
	s.cfg.data.Growth.Titles = map[int32]string{0: "零", 7: "旅人"}
	if got := send("[addtitle 7]"); !strings.HasPrefix(got, "Sc ") || l.State.Titles[0] != 7 || l.Titles[0].Text != "旅人" {
		t.Fatal(got)
	}
	if got := send("[addtitle 7]"); !strings.HasSuffix(got, textPacket("Zd", "GM command failed: title already owned.")) {
		t.Fatal(got)
	}
	l.State.IndexOfEqTitle = 0
	send("[deltitle 7]")
	if l.State.IndexOfEqTitle != -1 || l.State.Titles[0] != -1 || l.Titles[0].Maker != -1 {
		t.Fatal("equipped")
	}
	if got := send("[addtitle 0]"); l.State.Titles[0] != 0 || !strings.HasSuffix(got, textPacket("Zd", "GM command completed.")) {
		t.Fatal(got)
	}
	if got := send("[changeface 123]"); got != maskedNumbers("UU", 0x10000, 123)+textPacket("Zd", "FaceImageNumber = 123 (ok)") {
		t.Fatal(got)
	}
	if send("[changeface]") != send("[changeface -1]") || l.State.FaceImageNumber != 123 {
		t.Fatal("face")
	}
}
func TestGMStamps(t *testing.T) {
	s, v, send := gmFixture(t)
	it := v.login.Items[8]
	it.Fields[0], it.Fields[3], it.Fields[63], it.Fields[71] = 55, 48, 1, 2147483647
	it.Text[1] = "card"
	check := func(cmd, want string) {
		t.Helper()
		if got := send("[" + cmd + "]"); got != textPacket("Zd", want) {
			t.Fatal(cmd, got)
		}
	}
	check("addstampcnt 55 1", "bag slot 0: stampcount 2147483647 -> -2147483648")
	check("stampcount 8", "(card)stampcount: -2147483648")
	check("createtime 8", "card: 0 minutes.")
	check("createtime 8 2", "card: 2 minutes.")
	if it.Fields[67] != -20 {
		t.Fatal("time")
	}
	check("createtime 8 -2", "card: 0 minutes.")
	check("stampcount 9", "GM command failed: empty slot.")
	it.Fields[10] = 2
	check("hanko 8", "GM command failed: empty or ineligible item.")
	it.Fields[10] = 1
	s.cfg.messages[1063], s.cfg.messages[1064] = "%s %s", "clear"
	if got := send("[hanko 8]"); it.Text[4] != v.login.State.CDKey || !strings.HasPrefix(got, textPacket("Zd", "card a")+"rU ") {
		t.Fatal(got)
	}
	if got := send("[hanko 8]"); it.Text[4] != "" || !strings.HasPrefix(got, textPacket("Zd", "clear")) {
		t.Fatal(got)
	}
}
func TestGMSave(t *testing.T) {
	p, f := newPersistenceTest(t, 3)
	id, v := attachPlayer(t, p, "a")
	c := gmCall{s: &server{saves: p}, p: &link{entry: p.table.Find(id)}, v: v}
	v.guildWrite = &pendingJob{}
	if c.saveCharacter() != textPacket("Zd", "GM command failed: character unavailable for save.") {
		t.Fatal("barrier")
	}
	v.guildWrite = nil
	v.login.State.Gold = 42
	if c.saveCharacter() != textPacket("Zd", "Character save queued.") || c.saveCharacter() != textPacket("Zd", "Character save already pending.") {
		t.Fatal("submit")
	}
	v.login.State.Gold = 1
	drainUntil(t, p.queue, func() bool { return v.checkpoint == nil })
	if len(f.calls) != 1 || <-f.calls != 42 {
		t.Fatal("snapshot")
	}
}
