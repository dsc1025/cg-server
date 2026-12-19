package app

import (
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"strconv"
	"strings"
	"time"
)

func albumPacket(version int32, flags [32]int32) string {
	var album strings.Builder
	decimalFields(&album, flags[:30]...)
	return textPacket("Ilz "+protocol.Number(version), album.String())
}

func mapEffect(mask, enabled int32) string {
	return strings.TrimSuffix(Numbers("zzd", mask, enabled), "\n") + " \n"
}
func (s *server) entryTail(p *link, v *player, loc resource.Location, at time.Time) string {
	a := &v.login.State
	n := s.cfg.setup.Numbers
	var b strings.Builder
	if v.resolved >= 1 && v.resolved <= 4 {
		b.WriteString(textPacket("Zd", s.cfg.messages[int32(1377+v.resolved)]))
	}
	now := int32(at.Unix())
	v.timers.Daily(a, at)
	b.WriteString(Numbers("MTg", a.FeverHaveTime, 0))
	if v.resolved == 1 && a.DataFlags1&(1<<8) != 0 && v.timers.Active(a, now, true) {
		b.WriteString(Numbers("MTg", a.FeverHaveTime, 1))
	}
	b.WriteString(Numbers("Ov", a.Position))
	b.WriteString(albumPacket(n["albumversion"], a.Album))
	b.WriteString(textPacket("lSZ", p.ip))
	if a.RankDownFlags != 0 {
		b.WriteString(textPacket("Zd", s.cfg.messages[787]))
		a.RankDownFlags = 0
	}
	points, matches := n["mouselist"], n["mousecount"]
	if s.macroThresholds[0] != 0 {
		points, matches = s.macroThresholds[0], s.macroThresholds[1]
	}
	b.WriteString(Numbers("tq", points, matches))
	b.WriteString(v.effectPackets(s.cfg.data, loc, at))
	a.UpdateFame(now)
	if a.Debugger != 0 {
		label := int32(1500)
		if s.guildTimeActive {
			label = 1499
		}
		b.WriteString(textPacket("Zd", s.cfg.messages[label]))
	}
	return b.String()
}
func (s *server) entryPackets(p *link, v *player, m *resource.Map, at time.Time, recipient game.Recipient) ([]byte, error) {
	d, n := s.cfg.data, s.cfg.setup.Numbers
	a := &v.login.State
	loc := resource.Location{Group: int(a.MapID), Floor: uint32(a.Floor)}
	profile := int32(-1)
	if v.trial >= 8 {
		profile = s.world.RegisterProfile(v.presence)
		if profile < 0 {
			return nil, protocol.ErrFrame
		}
	}
	head := EntryHeader(a, m, int32(v.presence.Object.Number()), int32(at.Unix()), n["servernumber"], n["adjusttime"], [4]int32{d.Profile.Version, d.About.Version, n["mailcharge"], profile})
	maximum := max(1, int(s.cfg.primary.Integer("maxlevel", 130)))
	status, err := CharacterStatus(&v.login, d, maximum, false)
	if err != nil {
		return nil, err
	}
	skills, err := EntrySkills(&v.login, d)
	if err != nil {
		return nil, err
	}
	capTech := min(30, int(s.cfg.primary.Integer("maxtechlevel", 11)))
	if capTech < 0 {
		capTech = 11
	}
	tech, err := TechPackets(&v.login, d, capTech, p.login.kind, s.cfg.messages)
	if err != nil {
		return nil, err
	}
	view := inventoryView{s.cfg, &v.login, int32(at.Unix())}
	inventory, err := view.inventory()
	if err != nil {
		return nil, err
	}
	if !v.updateArea(d, resource.Point{Location: loc, X: int(a.X), Y: int(a.Y)}) {
		return nil, protocol.ErrFrame
	}
	area := Numbers("OaHi", v.area.Values[:]...)
	pets, err := entryPets(&v.login, d, maximum, s.itemRoll, view.petRecord)
	if err != nil {
		return nil, err
	}
	flags := Numbers("SkBD", a.EntryFlags())
	r, err := s.region([6]int32{a.MapID, a.Floor, a.X - 13, a.Y - 13, a.X + 14, a.Y + 14})
	if err != nil {
		return nil, err
	}
	a.LoginCount++
	record, err := s.playerRecord(v)
	if err != nil {
		return nil, err
	}
	own := textPacket("nsY", record)
	others, err := s.visiblePlayers(recipient)
	if err != nil {
		return nil, err
	}
	injury := v.injuryPacket()
	v.entryNotice = own + injury
	points := ""
	if a.LevelUpPoint > 0 {
		points = Numbers("kg", a.LevelUpPoint)
	}
	tail := s.addressBookPacket(v) + s.entryTail(p, v, loc, at) + s.entryChannels(v)
	if s.channelsEnabled() && a.Level < 30 && a.EndEvents[6]&0x100 != 0 {
		a.EndEvents[7] |= 0x4000000
		a.EndEvents[6] &^= 0x100
		added, removed, ok := v.login.UpdateTitles(&d.Growth, 0)
		if !ok {
			return nil, protocol.ErrFrame
		}
		tail += s.titleChanges(removed, added)
	}
	return []byte(strings.Join([]string{head, status, skills, tech, inventory, area, pets, flags, r.packet(), own, others, points, tail, injury}, "")), nil
}

func (s *server) titleChanges(removed, added int) string {
	var out string
	for i, count := range [...]int{removed, added} {
		if count == 0 {
			continue
		}
		unit := int32(1347)
		if count > 9 {
			unit++
		}
		text := strings.Replace(s.cfg.messages[int32(1341+i)], "%d", strconv.Itoa(count), 1)
		out += textPacket("Zd", loginText(strings.Replace(text, "%s", s.cfg.messages[unit], 1), 63))
	}
	return out
}
