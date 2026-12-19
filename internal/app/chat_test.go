package app

import (
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/storage"
	"io"
	"strings"
	"testing"
	"time"
)

func TestChatDelivery(t *testing.T) {
	for _, tc := range []struct {
		name, text string
		recipients []int
		expected   string
	}{
		{"private", "/w 旅人 a|b,c\\d", []int{9}, chatPacket(9, "P|W:a:a\\zb\\cc\\yd", 2, 1)},
		{"offline", "/W 无名 hi", nil, chatPacket(-1, "P|missing 无名", 4, 0)},
		{"new", "/n hello|x", []int{9}, chatPacket(0, "P|N:a:hello|x", 1, 0)},
		{"job", "/J hello", []int{1}, maskedNumbers("aPc", 0x8000000, 0) + chatPacket(0, "P|J:a:hello", 5, 0)},
		{"poor", "/j hi", nil, textPacket("Zd", "poor")},
		{"noJob", "/J hi", nil, textPacket("Zd", "job")},
		{"old", "/N hi", nil, textPacket("Zd", "old")},
		{"guild", "/G hi", []int{9}, chatPacket(0, "P|G:a:hi", 3, 0)},
		{"foreign", "/G hi", nil, textPacket("Zd", "foreign")},
		{"noGuild", "/G hi", nil, textPacket("Zd", "guild")},
		{"syntax", "/N", nil, textPacket("Zd", "syntax")},
		{"filter", "a[b]", nil, ""},
		{"near", "Hi | ,", []int{1}, chatPacket(0, "P|a: Hi \\z \\c", 0, 1)},
		{"party", "Hi", []int{3}, chatPacket(0, "P|[GP]a: Hi", 0, 1)},
		{"quiet", "Hi...", []int{1}, chatPacket(0, "P|a: Hi...", 0, 1)},
		{"force", "Hi...", []int{1, 2, 3, 4}, chatPacket(0, "P|a: Hi...", 0, 1)},
		{"battle", "Hi", []int{3}, chatPacket(0, "P|a: Hi", 0, 1)},
		{"sick", "Hi", []int{1}, chatPacket(0, "P|a#:#cough Hi", 0, 1)},
		{"disabled", "/j hi", []int{1}, chatPacket(0, "P|a: /j hi", 4, 1)},
	} {
		t.Run(tc.name, func(t *testing.T) {
			s, clients := visibilityServer(t)
			s.cfg.messages = map[int32]string{793: "P|J:%s:%s", 795: "P|N:%s:%s", 798: "P|W:%s:%s", 799: "missing %s", 804: "P|G:%s:%s", 794: "poor", 802: "job", 803: "old", 796: "foreign", 797: "guild", 471: "syntax", 1963: "cough"}
			p := s.links[0]
			v := s.observer(p)
			a := &v.login.State
			a.Gold = 1
			s.guilds = storage.GuildRegistry{1: {ID: 1}}
			for i := 0; i < 10; i++ {
				q := s.links[i]
				m := s.observer(q)
				b := &m.login.State
				b.BaseImageNumber = 100002
				b.Level = 15
				b.JobAncestry = 70
				b.GuildID = -1
				if i == 0 || i == 9 {
					b.Level = 14
					b.GuildID = 1
					b.Sequence, b.TitleID = int32(i+1), 0
					s.guilds[1].Members = append(s.guilds[1].Members, storage.GuildMember{Key: m.lock.Key, Sequence: b.Sequence})
				}
				if i == 0 || i == 1 {
					b.JobAncestry = 10
				}
				q.recipient.Guild = b.GuildID
				q.recipient.Battle = -1
				s.entryChannels(m)
			}
			s.observer(s.links[9]).login.State.Name = "旅人"
			q := s.links[1]
			other := s.observer(q)
			q.recipient.X = 41
			other.login.State.X = 41
			s.world.Objects.Move(other.presence.Object, cell(q))
			a.Dir = 2
			switch tc.name {
			case "poor":
				a.Gold = 0
			case "noJob":
				v.channels.job = 0
			case "old":
				v.channels.newcomer = false
			case "foreign":
				a.GuildID = 10001
				p.recipient.Guild = 10001
			case "noGuild":
				a.GuildID = -1
			case "filter":
				a.OtherFlags = 1
			case "party":
				v.walk.members[0] = s.links[3].entry.ID
				s.observer(s.links[3]).walk.follower = true
				a.DataFlags1 = 0x20
			case "force":
				a.OtherFlags = 2
			case "battle":
				for _, i := range []int{0, 1, 3} {
					s.observer(s.links[i]).walk.battle = true
					s.links[i].recipient.Battle = 2
				}
				q.recipient.Battle = 3
			case "sick":
				a.SickLevel = 100
				s.itemRoll = func(lo, hi int) int { return lo }
			case "disabled":
				s.cfg.primary = config.Primary{"usechannel": "0"}
			}
			r := gameplayRouter(s)
			wire := "uSr " + protocol.Number(a.X) + " " + protocol.Number(a.Y) + " " + protocol.Escape("P|"+prepared(tc.text, 254)) + " 4 3 1 \n"
			status, reply := r.route(p.entry, p.owner, []byte(wire), time.Unix(100, 0))
			if status != handled || string(reply) != tc.expected {
				t.Fatalf("reply %q want %q", reply, tc.expected)
			}
			if (tc.name == "poor" || tc.name == "job") != (a.Gold == 0) {
				t.Fatal("gold", a.Gold)
			}
			for i, client := range clients {
				if i == 0 || i == 10 {
					continue
				}
				want := "end\n"
				for _, to := range tc.recipients {
					if i == to {
						want = tc.expected[strings.Index(tc.expected, "zdr "):] + want
					}
				}
				s.sendSelection(s.links[i], []byte("end\n"))
				buf := make([]byte, len(want))
				if _, err := io.ReadFull(client, buf); err != nil || string(buf) != want {
					t.Fatalf("recipient %d: %q want %q %v", i, buf, want, err)
				}
			}
		})
	}
}
