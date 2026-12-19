package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"io"
	"strings"
	"testing"
	"time"
)

func TestTitleVisibility(t *testing.T) {
	s, clients := visibilityServer(t)
	p := s.links[0]
	v := s.observer(p)
	l := &v.login
	a := &l.State
	a.IndexOfEqTitle = -1
	s.cfg.data.Growth.Titles = map[int32]string{91: "traveler"}
	l.SetTitleSlot(47, character.Title{ID: 91, Maker: 7, Text: "traveler"})
	r := router{handlers: map[string]handler{"own_title": s.receiveTitle, "title": s.receiveTitle, "position": s.receivePosition}}
	send := func(line string) string {
		t.Helper()
		status, reply := r.route(p.entry, p.owner, []byte(line), time.Unix(100, 0))
		if status != handled {
			t.Fatal(status, line)
		}
		return string(reply)
	}
	check := func(out, title string) {
		t.Helper()
		record, err := s.playerRecord(v)
		notice := textPacket("nsY", record)
		if err != nil || !strings.Contains(out, notice) || !strings.Contains(record, "|"+title+"|0|0|") ||
			!strings.Contains(record, "|"+prepared(a.OwnTitle+"||", 255)+"|0|0|") {
			t.Fatal(out, record, err)
		}
		for _, index := range []int{1, 3} {
			buf := make([]byte, len(notice))
			if _, err := io.ReadFull(clients[index], buf); err != nil || string(buf) != notice {
				t.Fatal(index, string(buf), notice, err)
			}
		}
	}
	if send(Numbers("zGp", 48)) != "" || send(Numbers("tj", -1)) != "" || send(Numbers("tj", 46)) != "" {
		t.Fatal("invalid title slot")
	}
	out := send(Numbers("zGp", 47))
	if a.IndexOfEqTitle != 47 || !strings.HasPrefix(out, "Sc ") {
		t.Fatal(out)
	}
	check(out, "traveler")
	check(send(Numbers("zGp", 46)), "traveler")
	if a.IndexOfEqTitle != 47 {
		t.Fatal("empty slot replaced selection")
	}
	for _, tc := range []struct{ input, want string }{
		{"旅人 A", "旅人 A"},
		{strings.Repeat("旅", 11), strings.Repeat("旅", 10)},
		{"", ""},
	} {
		out = send(textPacket("ACwB", tc.input))
		if a.OwnTitle != tc.want || !strings.HasSuffix(out, textPacket("aPc", protocol.Number(0x40000000)+"|"+tc.want+"|")) {
			t.Fatal(tc, out)
		}
		check(out, "traveler")
	}
	out = send(Numbers("tj", 47))
	if a.IndexOfEqTitle != -1 || a.Titles[47] != -1 || a.TitleMakerIDs[47] != -1 || !strings.HasPrefix(out, "nsY ") {
		t.Fatal(out)
	}
	check(out, "")
	if send("ih\n") != Numbers("Ov", 1) || send("ih\n") != Numbers("Ov", 0) {
		t.Fatal("position toggle")
	}
	v.walk.battle = true
	if send("ih\n") != "" || a.Position != 0 {
		t.Fatal("position changed in battle")
	}
}
