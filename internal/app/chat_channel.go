package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/game"
	"strings"
)

type chatChannels struct {
	newcomer, joinedNew, joinedJob bool
	job                            int
}

func (s *server) channelsEnabled() bool {
	n := s.cfg.primary.Integer("usechannel", 1)
	return n == 1 || n < 0
}

func professionChannel(job int32) int {
	switch job {
	case 10, 20, 30, 40, 50, 120, 140, 150, 160, 1000:
		return 1
	case 60, 70, 80, 130:
		return 2
	case 90, 100, 110:
		return 3
	case 450, 460, 470, 1010:
		return 6
	}
	if job >= 200 && job <= 360 {
		return 4
	}
	if job >= 370 && job <= 440 {
		return 5
	}
	return 0
}

func (s *server) entryChannels(v *player) string {
	if !s.channelsEnabled() {
		return ""
	}
	a := &v.login.State
	c := chatChannels{newcomer: a.Level < 15, job: professionChannel(a.JobAncestry)}
	newCount, jobCount := 0, 0
	for _, other := range s.saves.players {
		if other == v || other.presence == nil {
			continue
		}
		if other.channels.joinedNew {
			newCount++
		}
		if other.channels.joinedJob && other.channels.job == c.job {
			jobCount++
		}
	}
	var out string
	if c.newcomer && newCount < 500 {
		c.joinedNew = true
		out += textPacket("Zd", s.cfg.messages[801])
	}
	if c.job > 0 && c.job <= 5 && jobCount < 200 {
		c.joinedJob = true
		out += textPacket("Zd", s.cfg.messages[800])
	}
	if a.LoginCount < 3 {
		out += textPacket("Zd", s.cfg.messages[465]) + textPacket("Zd", s.cfg.messages[466])
	}
	v.channels = c
	return out
}

func (s *server) privateChat(v *player, raw string, mode int32) string {
	_, rest, ok := strings.Cut(raw, " ")
	if !ok {
		return ""
	}
	name, body, ok := strings.Cut(rest, " ")
	if !ok || body == "" || name == "" {
		return ""
	}
	name = loginText(name, 127)
	var target *link
	var match *player
	for _, slot := range s.slots {
		q := s.links[slot]
		t := s.observer(q)
		if t != nil && t.login.State.Name == name && (match == nil || t.presence.Actor.Number() < match.presence.Actor.Number()) {
			target, match = q, t
		}
	}
	if target == nil {
		return chatPacket(-1, "P|"+prepared(fmt.Sprintf(s.cfg.messages[799], name), 2047), 4, 0)
	}
	packet := chatPacket(int32(match.presence.Object.Number()), fmt.Sprintf(s.cfg.messages[798], v.login.State.Name, body), 2, mode)
	s.sendSelection(target, []byte(packet))
	return packet
}

func (s *server) channelChat(p *link, v *player, text string, kind byte) (outcome, []byte) {
	a := &v.login.State
	notice := func(id int32) (outcome, []byte) { return handled, []byte(textPacket("Zd", s.cfg.messages[id])) }
	if len(text) < 3 || text[2] != ' ' {
		switch kind {
		case 'G':
			return notice(469)
		case 'J':
			return notice(470)
		default:
			return notice(471)
		}
	}
	var msg, color int32
	var out string
	guild := game.Audience{Scope: game.Guild, Source: p.recipient}
	switch kind {
	case 'N':
		if !v.channels.newcomer {
			return notice(803)
		}
		msg, color = 795, 1
	case 'J':
		if a.Gold <= 0 {
			return notice(794)
		}
		if v.channels.job < 1 {
			return notice(802)
		}
		if v.channels.job > 5 {
			return failed, nil
		}
		msg, color = 793, 5
		a.Gold--
		out = maskedNumbers("aPc", 0x8000000, a.Gold)
	case 'G':
		if a.GuildID <= 0 || a.GuildID != p.recipient.Guild {
			return notice(797)
		}
		if a.GuildID/10000 != s.cfg.setup.Numbers["servernumber"] {
			return notice(796)
		}
		if _, member := s.membership(v); member == nil {
			return notice(797)
		}
		msg, color = 804, 3
	}
	packet := chatPacket(int32(v.presence.Object.Number()), fmt.Sprintf(s.cfg.messages[msg], a.Name, text[3:]), color, 0)
	for _, slot := range s.slots {
		q := s.links[slot]
		t := s.observer(q)
		if t == nil {
			continue
		}
		switch kind {
		case 'N':
			if !t.channels.joinedNew {
				continue
			}
		case 'J':
			if !t.channels.joinedJob || t.channels.job != v.channels.job {
				continue
			}
		case 'G':
			if _, member := s.membership(t); member == nil {
				continue
			}
			if !guild.Includes(q.recipient) || t.login.State.GuildID != a.GuildID {
				continue
			}
		}
		if p == q {
			out += packet
		} else {
			s.sendSelection(q, []byte(packet))
		}
	}
	return handled, []byte(out)
}
