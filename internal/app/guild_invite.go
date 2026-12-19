package app

import (
	"fmt"
	"strconv"
	"strings"
	"time"

	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/session"
	"github.com/dsc1025/cg-server/internal/storage"
)

type guildInvitation struct {
	inviter  partyCandidate
	guild    *storage.Guild
	sequence int32
}

func guildParty(v *player) bool { return v.walk.follower || v.walk.members != [4]session.ID{} }

func (s *server) guildNearby(p *link, ref partyCandidate) (*link, *player) {
	peer := s.links[ref.id.Slot]
	t := s.observer(peer)
	if t == nil || peer.entry.ID != ref.id || t.presence.Object != ref.object || peer.recipient.Scene != p.recipient.Scene || t.walk.battle || t.login.State.OtherFlags&0x40 != 0 {
		return nil, nil
	}
	dx, dy := p.recipient.X-peer.recipient.X, p.recipient.Y-peer.recipient.Y
	if dx < -1 || dx > 1 || dy < -1 || dy > 1 {
		return nil, nil
	}
	return peer, t
}

func guildWindow(kind, mask, seq int32, text string) string {
	return strings.TrimSuffix(Numbers("BZ", kind, mask, seq, -1), "\n") + protocol.Escape(prepared(text, 2047)) + " \n"
}

func eligibleGuildTarget(v *player) bool {
	return v != nil && !guildParty(v) && v.trial > 6 && v.login.State.GuildID == -1 && v.login.State.DataFlags1&0x400 != 0 && v.guildWrite == nil
}

func (s *server) acceptGuild(p *link, v *player, at time.Time) string {
	invite := v.guildInvite
	v.guildInvite = nil
	if invite == nil || !eligibleGuildTarget(v) {
		return ""
	}
	peer, inviter := s.guildNearby(p, invite.inviter)
	if inviter == nil || guildParty(inviter) {
		return s.mailNotice(1439, "")
	}
	g, owner := s.membership(inviter)
	if g == nil || g != invite.guild || owner.Sequence != invite.sequence || g.Permissions[owner.Title]&1 == 0 || guildIdentity(g, v.lock.Key) != nil {
		return s.mailNotice(1439, "")
	}
	if len(g.Members) >= 100 {
		return s.mailNotice(1440, "")
	}
	m, ok := s.newGuildMember(g, v)
	if !ok {
		return ""
	}
	s.changeMember(g, m, 31, at, func() {
		if s.observer(p) == v {
			s.sendSelection(p, []byte(s.mailNotice(1433, g.Name)))
		}
		if s.observer(peer) == inviter {
			s.sendSelection(peer, []byte(s.mailNotice(1432, m.Name)))
		}
	})
	return ""
}

func (s *server) newGuildMember(g *storage.Guild, v *player) (storage.GuildMember, bool) {
	seq := s.guildSequences[g.ID]
	for _, m := range g.Members {
		seq = max(seq, m.Sequence)
	}
	if seq == 1<<31-1 || guildIdentity(g, v.lock.Key) != nil {
		return storage.GuildMember{}, false
	}
	a := &v.login.State
	return storage.GuildMember{Key: v.lock.Key, Level: a.Level, Image: a.FaceImageNumber, Sequence: seq + 1, Title: -1, Name: a.Name, OwnTitle: a.OwnTitle}, true
}

func (s *server) receiveGuildInvite(q request) (outcome, []byte) {
	n := func(i int) int32 { return protocol.Integer(protocol.Field(q.fields, i)) }
	window := q.fields[0] == "xD"
	if window && n(3) != 388 && n(3) != 389 {
		return unmatched, nil
	}
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry {
		return handled, nil
	}
	s.verifyWalk(p, v, n(1), n(2))
	if v.walk.battle || v.login.State.OtherFlags&0x40 != 0 {
		return handled, nil
	}
	if window {
		if n(4) != -1 {
			return handled, nil
		}
		if n(5) == 2 {
			if n(3) == 389 {
				if invite := v.guildInvite; invite != nil {
					if peer, _ := s.guildNearby(p, invite.inviter); peer != nil {
						s.sendSelection(peer, []byte(s.mailNotice(1434, "")))
					}
				}
				v.guildInvite = nil
			} else {
				v.guildTargets = nil
			}
			return handled, nil
		}
		if n(3) == 389 {
			return handled, []byte(s.acceptGuild(p, v, q.now))
		}
	}
	g, owner := s.membership(v)
	if g == nil {
		return handled, nil
	}
	if guildParty(v) {
		return handled, []byte(s.mailNotice(1441, ""))
	}
	if len(g.Members) >= 100 {
		return handled, []byte(s.mailNotice(1440, ""))
	}
	if g.Permissions[owner.Title]&1 == 0 {
		return handled, []byte(s.mailNotice(1458, ""))
	}
	refs := v.guildTargets
	v.guildTargets = nil
	var ref partyCandidate
	if window {
		index, _ := strconv.Atoi(protocol.Unescape(protocol.Field(q.fields, 6)))
		if index < 1 || index > len(refs) {
			return handled, nil
		}
		ref = refs[index-1]
	} else {
		var names strings.Builder
		names.WriteString(s.cfg.messages[1438])
		objects := s.world.Objects.At(frontCell(p, v))
		reason := int32(0)
		for _, h := range objects[:min(len(objects), 32)] {
			for _, slot := range s.slots {
				peer := s.links[slot]
				other := s.observer(peer)
				if other == nil || other == v || other.presence.Object != h {
					continue
				}
				if reason == 0 {
					reason = 1431
				}
				if other.walk.battle || other.login.State.OtherFlags&0x40 != 0 {
					continue
				}
				if guildParty(other) {
					reason = 1442
					continue
				}
				if other.login.State.GuildID != -1 {
					reason = 1443
					continue
				}
				if !eligibleGuildTarget(other) {
					continue
				}
				v.guildTargets = append(v.guildTargets, partyCandidate{peer.entry.ID, h})
				names.WriteString(other.login.State.Name + "\n")
				break
			}
			if len(v.guildTargets) == 10 {
				break
			}
		}
		switch len(v.guildTargets) {
		case 0:
			if reason != 0 {
				return handled, []byte(s.mailNotice(reason, ""))
			}
			return handled, nil
		case 1:
			ref = v.guildTargets[0]
			v.guildTargets = nil
		default:
			if !p.entry.OpenWindow(-1, 388, -1, 0, 1, 2) {
				return handled, nil
			}
			return handled, []byte(guildWindow(2, 2, 388, names.String()))
		}
	}
	peer, t := s.guildNearby(p, ref)
	if !eligibleGuildTarget(t) || peer.entry.HasWindow(-1, 389) || !peer.entry.OpenWindow(-1, 389, -1, 1, 2) {
		return handled, nil
	}
	t.guildInvite = &guildInvitation{partyCandidate{p.entry.ID, v.presence.Object}, g, owner.Sequence}
	prompt := fmt.Sprintf(s.cfg.messages[1435], v.login.State.Name, g.Name)
	s.sendSelection(peer, []byte(guildWindow(0, 3, 389, loginText(prompt, 255))))
	msg := int32(1436)
	if window {
		msg = 1437
	}
	return handled, []byte(s.mailNotice(msg, t.login.State.Name))
}
