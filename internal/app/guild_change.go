package app

import (
	"context"
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"slices"
	"strconv"
	"time"

	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/session"
	"github.com/dsc1025/cg-server/internal/storage"
)

func (s *server) queueGuildChange(g *storage.Guild, c storage.GuildChange, apply func()) bool {
	return s.submitGuildChange(g, c, apply, nil)
}

func (s *server) submitGuildChange(g *storage.Guild, c storage.GuildChange, apply func(), failed func()) bool {
	if s.guildDB == nil || s.saves == nil || s.saves.queue == nil || s.guildUpdates[g.ID] != nil {
		return false
	}
	if s.guildUpdates == nil {
		s.guildUpdates = map[int32]*pendingJob{}
	}
	key := c.Member
	if key.Account == "" {
		key = g.Leader
	}
	c.ID, c.Server = g.ID, g.Server
	targets := map[session.ID]*player{}
	var accounts []character.AccountID
	for k := range c.Demote {
		accounts = append(accounts, k.Account)
	}
	if c.Transfer != nil {
		accounts = append(accounts, c.Transfer.Actor.Key.Account)
	}
	for id, v := range s.saves.players {
		if _, demote := c.Demote[v.lock.Key]; demote || v.lock.Key == c.Member || c.Transfer != nil && v.lock.Key == c.Transfer.Actor.Key {
			if v.guildWrite != nil {
				return false
			}
			targets[id] = v
		}
	}
	db := s.guildDB
	var job *pendingJob
	job = s.saves.queue.submit(orderedJob{kind: jobGuildChange, key: key, accounts: accounts, work: func(ctx context.Context) error { return db.ChangeGuild(ctx, c) }, done: func(err error) {
		if s.guildUpdates[g.ID] != job {
			return
		}
		delete(s.guildUpdates, g.ID)
		for _, target := range targets {
			if target.guildWrite == job {
				target.guildWrite = nil
			}
		}
		if err != nil || s.guilds[g.ID] != g {
			if failed != nil {
				failed()
			}
			return
		}
		for sid := range targets {
			if snap, ok := s.saves.pending[sid]; ok {
				s.saves.pending[sid] = snap.WithGuildChange(c)
			}
		}
		apply()
	}})
	if job == nil {
		return false
	}
	s.guildUpdates[g.ID] = job
	for _, target := range targets {
		target.guildWrite = job
	}
	return true
}

func (s *server) refreshGuildPlayer(p *link, v *player) {
	p.recipient.Guild = v.login.State.GuildID
	s.guildDisplay(v)
	s.contactPresence(v, true)
	if record, err := s.playerRecord(v); err == nil {
		s.nearbyPacket(p.recipient, nil, textPacket("nsY", record))
	}
}

func (s *server) changeMember(g *storage.Guild, m storage.GuildMember, after int32, at time.Time, notify func()) bool {
	c := storage.GuildChange{Member: m.Key, Sequence: m.Sequence, Before: m.Title, After: after}
	return s.queueGuildChange(g, c, func() { s.applyMember(g, m, after, at, notify) })
}

func (s *server) applyMember(g *storage.Guild, m storage.GuildMember, after int32, at time.Time, notify func()) {
	before := m.Title
	g.Updated = int32(at.Unix())
	p, v := s.onlineCharacter(m.Key)
	if after == -1 {
		if s.guildSequences == nil {
			s.guildSequences = map[int32]int32{}
		}
		s.guildSequences[g.ID] = max(s.guildSequences[g.ID], m.Sequence)
		g.Members = slices.DeleteFunc(g.Members, func(row storage.GuildMember) bool { return row.Key == m.Key && row.Sequence == m.Sequence })
		s.guildBroadcast(g, nil, Numbers("oRut", m.Sequence)+guildStamp(g))
		if notify != nil {
			notify()
		}
		if v != nil && v.login.State.GuildID == g.ID && v.login.State.Sequence == m.Sequence {
			clearMembership(&v.login.State)
			s.refreshGuildPlayer(p, v)
			s.sendSelection(p, []byte(Numbers("frQp", g.ID)+s.mailNotice(1468, "")))
		}
		if len(g.Members) < 5 {
			s.guildBroadcast(g, nil, s.mailNotice(1470, ""))
			s.beginDissolution(g, nil)
		}
		return
	}
	if m.Title == -1 {
		m.Title = after
		g.Members = append(g.Members, m)
	} else if row := guildIdentity(g, m.Key); row != nil {
		row.Title = after
	}
	row := guildIdentity(g, m.Key)
	if row == nil {
		return
	}
	if v == nil {
		row.Online = 0
		s.guildBroadcast(g, nil, textPacket("Kka "+protocol.Number(row.Sequence), loginText(guildRecord(*row), 95))+guildStamp(g))
		return
	}
	a := &v.login.State
	if before == -1 {
		clearMembership(a)
	}
	a.GuildID, a.Sequence, a.TitleID = g.ID, m.Sequence, after
	s.refreshGuildPlayer(p, v)
	s.guildPresence(v, true, at)
	out := guildOwn(g, row)
	if before == -1 {
		out += s.guildPackets(v) + "GC  \n"
	} else {
		out += textPacket("Kka "+protocol.Number(row.Sequence), loginText(guildRecord(*row), 95)) + guildStamp(g)
	}
	s.sendSelection(p, []byte(out))
	if notify != nil {
		notify()
	}
}

func (s *server) receiveGuildChange(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry {
		return handled, nil
	}
	g, actor := s.membership(v)
	if actor == nil {
		return handled, nil
	}
	leader := actor.Title == 0 && actor.Key == g.Leader
	n := func(i int) int32 { return protocol.Integer(protocol.Field(q.fields, i)) }
	op := q.fields[0]
	switch op {
	case "XIsR":
		if n(1) == g.ID && actor.Title == 0 {
			return handled, []byte(s.mailNotice(1456, ""))
		}
		if n(1) == g.ID && actor.Title != 0 {
			s.changeMember(g, *actor, -1, q.now, nil)
		}
	case "dbQC", "uHb":
		for _, m := range g.Members {
			if m.Sequence != n(1) || m.Title < 0 {
				continue
			}
			if m.Title == 0 {
				if op == "dbQC" {
					return handled, []byte(s.mailNotice(1457, ""))
				}
				if leader {
					return handled, []byte(s.mailNotice(1454, ""))
				}
				break
			}
			if op == "dbQC" {
				if m.Key != actor.Key && g.Permissions[actor.Title]&2 == 0 {
					return handled, []byte(s.mailNotice(1458, ""))
				}
				s.changeMember(g, m, -1, q.now, func() {
					if m.Key != v.lock.Key && s.observer(p) == v {
						s.sendSelection(p, []byte(s.mailNotice(1467, m.Name)))
					}
				})
			} else if title := n(2); leader && title > 0 && title < 32 && g.Permissions[title] != 0 && m.Title != title {
				s.changeMember(g, m, title, q.now, nil)
			}
			break
		}
	case "GY":
		title := n(1)
		if !leader || title < 0 || title >= 32 {
			return handled, nil
		}
		name := loginText(protocol.Unescape(protocol.Field(q.fields, 3)), 31)
		bits := (n(2) | 64) & 255
		if title == 0 {
			bits = 159
		}
		if name == g.Titles[title] && bits == g.Permissions[title] {
			return handled, nil
		}
		c := storage.GuildChange{Title: title, Name: name, Permissions: bits}
		s.queueGuildChange(g, c, func() { s.applyGuildInfo(g, c, q.now) })
	case "Ufm":
		field := n(1)
		text := protocol.Unescape(protocol.Field(q.fields, 2))
		if !leader {
			if field == 6 {
				value, _ := strconv.ParseInt(text, 10, 32)
				v.login.State.SortType = int32(value)
			}
			return handled, nil
		}
		if field != 2 && field != 3 {
			return handled, nil
		}
		text = loginText(text, 31)
		c := storage.GuildChange{Title: -1, Name: g.Name, Room: g.Room}
		if field == 2 {
			c.Name = text
		} else {
			c.Room = text
		}
		if c.Name == g.Name && c.Room == g.Room {
			return handled, nil
		}
		s.queueGuildChange(g, c, func() { s.applyGuildInfo(g, c, q.now) })
	}
	return handled, nil
}

func (s *server) applyGuildInfo(g *storage.Guild, c storage.GuildChange, at time.Time) bool {
	ok := true
	if c.Title == -1 && !c.ClearTitles {
		name, room := g.Name != c.Name, g.Room != c.Room
		g.Name, g.Room, g.Updated = c.Name, c.Room, int32(at.Unix())
		if name {
			for _, m := range g.Members {
				if peer, t := s.onlineCharacter(m.Key); t != nil {
					s.refreshGuildPlayer(peer, t)
				}
			}
			ok = s.guildBroadcast(g, nil, textPacket("aDn", fmt.Sprintf("4|%s|", prepared(c.Name, 127))))
		}
		if room {
			ok = s.guildBroadcast(g, nil, textPacket("aDn", fmt.Sprintf("8|%s|", prepared(c.Room, 127)))) && ok
		}
		return ok
	}
	first, last := c.Title, c.Title
	if c.ClearTitles {
		first, last = 0, 31
	}
	for i := first; i <= last; i++ {
		g.Titles[i], g.Permissions[i] = c.Name, c.Permissions
		ok = s.guildBroadcast(g, nil, guildTitles(g, i)) && ok
		for _, m := range g.Members {
			if m.Title != i {
				continue
			}
			if peer, t := s.onlineCharacter(m.Key); t != nil {
				if current, _ := s.membership(t); current != g {
					continue
				}
				s.refreshGuildPlayer(peer, t)
				s.sendSelection(peer, []byte(guildOwn(g, &m)))
				ok = ok && !peer.entry.Closing
			}
		}
	}
	return ok
}
