package app

import (
	"fmt"
	"strings"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/storage"
)

func (s *server) syncGuildGuardians(g *storage.Guild) {
	if s.world == nil {
		return
	}
	if s.world.GuildGuardians == nil {
		s.world.GuildGuardians = make(map[int32]*[3]game.GuildGuardian)
	}
	slots := s.world.GuildGuardians[g.ID]
	if slots == nil {
		slots = new([3]game.GuildGuardian)
		s.world.GuildGuardians[g.ID] = slots
	}
	for i, r := range g.Guardians {
		slots[i] = game.GuildGuardian{Active: r.Active, DisplaySlot: i + 1, Type: int(r.Type), Name: r.Name, Fields: r.Fields}
	}
}

func guildIdentity(g *storage.Guild, key character.Key) *storage.GuildMember {
	if g != nil {
		for i := range g.Members {
			if g.Members[i].Key == key {
				return &g.Members[i]
			}
		}
	}
	return nil
}

func (s *server) membership(v *player) (*storage.Guild, *storage.GuildMember) {
	a := &v.login.State
	g := s.guilds[a.GuildID]
	m := guildIdentity(g, v.lock.Key)
	if m == nil || m.Sequence != a.Sequence || m.Title != a.TitleID || m.Title < 0 || m.Title >= 32 {
		return nil, nil
	}
	return g, m
}

func clearMembership(a *character.State) {
	a.GuildID, a.TitleID, a.Sequence = -1, -1, -1
	a.MonsterCloseness, a.SortType = [3]int32{}, 0
}

func (s *server) restoreMembership(a *character.State, key character.Key) {
	if s.guilds == nil || a.GuildID < 0 {
		return
	}
	m := guildIdentity(s.guilds[a.GuildID], key)
	if m == nil || m.Title == -1 {
		clearMembership(a)
		return
	}
	if m.Title < 0 || m.Title >= 32 {
		m.Title = 31
	}
	a.Sequence, a.TitleID = m.Sequence, m.Title
}

func guildPermissions(g *storage.Guild, title int32) int32 {
	bits := g.Permissions[title]
	if title == 0 {
		bits |= 128
	}
	return bits
}

func guildTitles(g *storage.Guild, index int32) string {
	first, count := index, int32(1)
	if first == -1 {
		first, count = 0, 32
	}
	var b strings.Builder
	decimalFields(&b, count)
	for i := first; i < first+count; i++ {
		if g.Permissions[i] == 0 && g.Titles[i] == "" {
			fmt.Fprintf(&b, "%d|||", i)
			continue
		}
		fmt.Fprintf(&b, "%d|%d|%s|", i, guildPermissions(g, i), g.Titles[i])
	}
	return textPacket("znv", b.String())
}

func guildRecord(m storage.GuildMember) string {
	combined := prepared(m.Name, 63) + "|" + m.OwnTitle
	return loginText(fmt.Sprintf("1|%d|%s|%d|%d|%d|%d|%d|", m.Sequence, prepared(combined, 127), m.Sequence, m.Level, m.Online, m.Image, m.Title), 143)
}

func guildRoster(g *storage.Guild) string {
	var b strings.Builder
	for _, m := range g.Members {
		if m.Title == -1 {
			continue
		}
		line := guildRecord(m)
		if b.Len()+len(line) > 14334 {
			break
		}
		b.WriteString(line)
	}
	return textPacket("yuD", strings.TrimSuffix(b.String(), "|"))
}

func guildStamp(g *storage.Guild) string {
	return textPacket("aDn", fmt.Sprintf("%s|%d|", protocol.Number(0x20), g.Updated))
}

func guildOwn(g *storage.Guild, m *storage.GuildMember) string {
	return textPacket("aDn", fmt.Sprintf("%s|%d|%d|%d|", protocol.Number(0x130), m.Title, g.Updated, guildPermissions(g, m.Title)))
}

func (s *server) guildPackets(v *player) string {
	g, m := s.membership(v)
	if m == nil {
		return textPacket("aDn", "2|-1|")
	}
	names := [3]string{" ", " ", " "}
	for i, r := range g.Guardians {
		if r.UseValue() == 1 {
			names[i] = prepared(r.Name, 511)
		}
	}
	status := fmt.Sprintf("1|%d|%s|%s|%d|%d|%d|%d|%d|%s|%s|%s|%d|", g.ID, prepared(g.Name, 511), prepared(g.Room, 511), m.Title, g.Updated, v.login.State.SortType, g.Server, guildPermissions(g, m.Title), names[0], names[1], names[2], m.Sequence)
	return textPacket("aDn", status) + guildRoster(g) + guildTitles(g, -1)
}

func (s *server) guildBroadcast(g *storage.Guild, except *player, data string) bool {
	ok := true
	for _, member := range g.Members {
		p, v := s.onlineCharacter(member.Key)
		if v == nil || v == except {
			continue
		}
		if current, _ := s.membership(v); current == g {
			s.sendSelection(p, []byte(data))
			ok = ok && !p.entry.Closing
		}
	}
	return ok
}

func (s *server) guildPresence(v *player, online bool, at time.Time) {
	g, m := s.membership(v)
	if m == nil {
		return
	}
	a := &v.login.State
	m.Level, m.Image, m.Name, m.OwnTitle = a.Level, a.FaceImageNumber, a.Name, a.OwnTitle
	m.Online = 0
	if online {
		m.Online = s.cfg.setup.Numbers["servernumber"]
	}
	g.Updated = int32(at.Unix())
	s.guildBroadcast(g, v, textPacket("Kka "+protocol.Number(m.Sequence), loginText(guildRecord(*m), 95))+guildStamp(g))
}

func (s *server) receiveGuildRoster(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry {
		return handled, nil
	}
	g, _ := s.membership(v)
	if g == nil || protocol.Integer(protocol.Field(q.fields, 1)) >= g.Updated {
		return handled, nil
	}
	return handled, []byte(guildStamp(g) + guildRoster(g))
}
