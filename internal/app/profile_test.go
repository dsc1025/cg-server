package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/storage"
	"io"
	"strings"
	"testing"
	"time"
)

func TestProfilePrivacy(t *testing.T) {
	s, clients := visibilityServer(t)
	s.cfg.messages = map[int32]string{1321: "hidden %s"}
	d := s.cfg.data
	d.Profile = resource.Categories{Version: 3, Entries: []resource.Category{{ID: 1, Value: 5, Text: "地域"}, {ID: 2, Value: 6, Text: "喜 好"}}}
	d.About = resource.Categories{Version: 4, Entries: []resource.Category{{ID: 3, Value: 7, Text: "介绍"}}}
	d.Skills = &resource.Skills{JobIndex: map[int32]int{0: 0}, Jobs: []resource.Job{{Names: [2]string{"旅行 者"}}}}
	r := router{handlers: map[string]handler{}}
	for _, op := range []string{"HoW", "TLKH", "wD", "lz", "Ot"} {
		r.handlers[candidates(op)[0]] = s.receiveProfile
	}
	send := func(slot int, line string) string {
		t.Helper()
		p := s.links[slot]
		status, b := r.route(p.entry, p.owner, []byte(line), time.Unix(100, 0))
		if status != handled {
			t.Fatal(line, status)
		}
		return string(b)
	}
	v := s.observer(s.links[0])
	friend := s.observer(s.links[7])
	stranger := s.observer(s.links[8])
	for _, m := range []*player{friend, v, stranger} {
		m.trial = 8
		s.world.RegisterProfile(m.presence)
	}
	idx := s.world.ProfileIndex(v.presence)
	if idx != 1 {
		t.Fatal(idx)
	}
	a := &v.login.State
	a.Name, a.OwnTitle, a.Level, a.FaceImageNumber = "旅 人", "称号", 25, 100002
	a.GuildID, a.Sequence = 10, 5
	v.guildName = "家族"
	friend.login.State.GuildID = 10
	row := make([]storage.Cell, 12)
	for i, x := range map[int]string{2: "4", 6: "1", 7: "a"} {
		row[i] = storage.Cell{Text: x, Valid: true}
	}
	friend.bundle.Contacts = storage.Rows{row}
	want := textPacket("eZT", "3|1|5|地域|2|6|喜 好") + textPacket("IUn", "4|3|7|介绍")
	if got := send(0, Numbers("HoW", 3)); got != want {
		t.Fatal(got)
	}
	update := "Ot 1 " + protocol.Escape("a b") + " 2 c 3 d " + protocol.Escape("甲|乙") + " \n"
	send(0, update)
	check := func(expect string) {
		t.Helper()
		for _, tc := range [][3]int32{{0, 2, idx}, {7, 0, 4}, {7, 1, 5}, {8, 3, 0}, {8, 2, idx}} {
			if got := send(int(tc[0]), Numbers("TLKH", tc[1], tc[2])); got != expect {
				t.Fatalf("%v got %q want %q", tc, got, expect)
			}
		}
	}
	hidden := textPacket("Zd", "hidden 旅 人")
	check(hidden)
	send(0, Numbers("lz", 1))
	send(0, Numbers("lz", 1))
	detail := strings.Join([]string{"DpSY", protocol.Escape(a.Name), protocol.Number(a.Level), protocol.Escape("旅行 者"), a.OwnTitle, v.guildName, protocol.Number(a.FaceImageNumber), "1", protocol.Escape("a b"), "2", "c", "3", "d", "甲|乙"}, " ") + " \n"
	check(detail)
	if got := send(8, Numbers("TLKH", 1, 5)); got != "" {
		t.Fatal("unrelated guild", got)
	}
	row[6].Text = "2"
	if got := send(7, Numbers("TLKH", 0, 4)); got != "" {
		t.Fatal("wrong registration", got)
	}
	row[6].Text = "1"
	if d.Profile.Entries[0].Counts[0] != 1 || d.About.Entries[0].Counts[2] != 1 {
		t.Fatal("counts")
	}
	v.stallID = 3
	send(0, "Ot 2 A 1 B 3 C D \n")
	if got := send(8, Numbers("TLKH", 3, 0)); got != "" || v.profile.fields[0] != 1 {
		t.Fatal("stall", got)
	}
	v.stallID = 0
	send(0, Numbers("lz", 0))
	check(hidden)
	if d.Profile.Entries[0].Counts[0] != 0 || d.About.Entries[0].Counts[2] != 0 {
		t.Fatal("hide")
	}
	send(0, Numbers("lz", 1))
	long := strings.Repeat("汉", 50)
	send(0, "Ot 2 "+long+" 1 B 3 C "+long+" \n")
	if len(v.profile.texts[0]) != 27 || len(v.profile.texts[3]) != 117 || d.Profile.Entries[0].Counts[0] != 0 || d.Profile.Entries[1].Counts[0] != 1 {
		t.Fatal("update", v.profile)
	}
	connect := func() { v.profile.contacts[1] = friend.lock.Key; friend.profile.contacts[2] = v.lock.Key }
	read := func() {
		t.Helper()
		want := textPacket("cNB", "1|旅 人")
		buf := make([]byte, len(want))
		if _, err := io.ReadFull(clients[7], buf); err != nil || string(buf) != want {
			t.Fatal(string(buf), err)
		}
	}
	connect()
	send(0, "wD 0 wrong \n")
	if friend.profile.contacts[2] != v.lock.Key {
		t.Fatal("name mismatch")
	}
	send(0, "wD 0 h \n")
	read()
	if v.profile.contacts[1] != (character.Key{}) || friend.profile.contacts[2] != (character.Key{}) {
		t.Fatal("remove")
	}
	connect()
	s.removePlayer(s.links[0].entry.ID, v)
	read()
	if !s.world.Leave(v.presence) || s.world.Profile(idx) != nil || friend.profile.contacts[2] != (character.Key{}) || d.Profile.Entries[1].Counts[0] != 0 || send(8, Numbers("TLKH", 2, idx)) != "" {
		t.Fatal("close")
	}
	stranger.trial = 7
	send(8, Numbers("lz", 1))
	if stranger.profile.visibility != 0 {
		t.Fatal("trial")
	}
}
