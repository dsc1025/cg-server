package character

import "github.com/dsc1025/cg-server/internal/resource"

type Item struct {
	Fields                 [79]int32
	Text                   [13]string
	Enabled, Participating bool
}
type Skill struct {
	ID, Level, Experience, Sequence, ExperienceAdjustment, CostAdjustment int32
	Techs                                                                 []int32
}

var baseFields = [7]int{27, 28, 18, 19, 20, 21, 22}
var modifierFields = [18]int{29, 30, 31, 23, 24, 25, 26, 39, 40, 41, 42, 43, 44, 36, 37, 38, 74, 55}

func (i *Item) scale(index int) int32 {
	v := i.Fields[index]
	half, current := i.Fields[13]/2, i.Fields[65]
	if half <= max(0, current) || v == 0 {
		return v
	}
	ratio := float32(current) / float32(half)
	if v < 0 {
		return trunc(float64(float32((1-ratio)*float32(v)) + float32(v)))
	}
	return trunc(float64(float32(v) * ratio))
}
func adjusted(v, flat, percent int32) int32 {
	rate := float64(percent) * .01
	return trunc(float64(rate*float64(v)) + float64(v) + float64(flat))
}
func increment(v, n int32, percent bool) int32 {
	if percent {
		n = trunc(float64(float32(float32(v)*float32(n)) / 100))
	}
	return v + n
}
func (s *Status) elements(f []int32, index int, percent bool) {
	for j := range 2 {
		if id := f[index+j]; id >= 1 && id <= 4 {
			s.Elements[id-1] = increment(s.Elements[id-1], f[index+2+j], percent)
		}
	}
}
func (s *Status) suits(items []*Item, table []resource.Suit, r StatRules, luck *int32, pet bool) error {
	for _, set := range table {
		if len(s.Suits) >= 16 {
			break
		}
		if set.Count < 0 || set.Count > 128 {
			return ErrStatus
		}
		matches := int32(0)
		for _, item := range items[:min(8, len(items))] {
			if item == nil || !item.Enabled {
				continue
			}
			for _, id := range set.IDs[:set.Count] {
				if id == item.Fields[0] {
					matches++
				}
			}
		}
		if matches < set.Fields[5] {
			continue
		}
		s.Suits = append(s.Suits, set.Fields[0])
		f := set.Fields
		for _, first := range table {
			if first.Fields[0] == f[0] {
				f = first.Fields
				break
			}
		}
		if f[6] <= 0 {
			continue
		}
		percent := f[6] == 1
		for i, k := range [...]int{16, 17, 7, 8, 9, 10, 11} {
			s.Values[i] = increment(s.Values[i], f[k], percent)
		}
		for i, k := range [...]int{18, 19, 20, 12, 13, 14, 15, 28, 29, 30, 31, 32, 33, 25, 26, 27, 34, 35} {
			if pet && (i == 1 || i == 2 || i >= 13) {
				continue
			}
			v := increment(s.Modifiers[i], f[k], percent)
			if i > 0 {
				low := int32(-100)
				if i < 3 {
					low = 0
				}
				v = max(low, min(r.Max[i], v))
			}
			s.Modifiers[i] = v
		}
		s.elements(f[:], 21, percent)
		for i, v := range s.Elements {
			s.Elements[i] = min(100, max(0, v))
		}
		*luck = max(1, min(*luck, r.Max[0]))
	}
	return nil
}
func (s *Status) equipment(items []*Item, r StatRules) {
	s.PeriodicActive = false
	for _, item := range items[min(8, len(items)):] {
		if item == nil || item.Fields[45] != 22 || item.Fields[47] <= 0 {
			continue
		}
		s.PeriodicActive = true
		for i, k := range baseFields {
			s.Values[i] += item.Fields[k]
		}
		for i, k := range modifierFields[:16] {
			if i != 1 {
				s.Modifiers[i] += item.Fields[k]
			}
		}
		s.elements(item.Fields[:], 32, false)
		break
	}
	var base [2][7]int32
	var mods [2][18]int32
	for _, item := range items {
		if item == nil || !item.Participating {
			continue
		}
		f := item.Fields
		if f[45] == 6 && uint32(f[46]) <= 11 {
			s.Tribe = f[46]
		}
		if f[45] == 11 {
			s.Special = f[46]
		}
		mode := 0
		if f[17] != 0 {
			mode = 1
		}
		for i, k := range baseFields {
			base[mode][i] += item.scale(k)
		}
		for i, k := range modifierFields {
			mods[mode][i] += item.scale(k)
		}
		s.elements(f[:], 32, false)
	}
	for i, low := range [...]int32{1, 1, 0, -100, -100, -100, -100} {
		s.Values[i] = max(low, adjusted(s.Values[i], base[0][i], base[1][i]))
	}
	for i, v := range s.Modifiers {
		low, high := int32(-100), r.Max[i]
		if i == 0 {
			low, high = 1, 5
		} else if i < 3 || i >= 16 {
			low = 0
		}
		s.Modifiers[i] = max(low, min(high, adjusted(v, mods[0][i], mods[1][i])))
	}
	for i, v := range s.Elements {
		s.Elements[i] = min(v, 100)
	}
}
func prepareEquipment(state *State, items []*Item, defs *resource.Skills) (int32, error) {
	level := state.Level
	job, found := defs.JobIndex[state.MainJob]
	rank := func(item *Item) (int32, error) {
		if !found {
			return 1<<31 - 1, nil
		}
		kind := item.Fields[3]
		if kind == 55 {
			kind = 17
		}
		if kind < 0 || kind >= 62 {
			return 0, ErrStatus
		}
		return defs.Jobs[job].Fields[9+kind], nil
	}
	for _, item := range items[:min(8, len(items))] {
		if item == nil {
			continue
		}
		n, err := rank(item)
		if err != nil {
			return 0, err
		}
		if n >= item.Fields[11] && item.Fields[45] == 12 {
			level = min(level, item.Fields[46])
		}
	}
	for i, item := range items {
		if item == nil {
			continue
		}
		item.Enabled, item.Participating = true, false
		f := item.Fields
		if i >= 8 && (f[63] == 0 || f[16] == 0) || f[65] < 1 && f[4]&32 != 0 {
			continue
		}
		n, err := rank(item)
		if err != nil {
			return 0, err
		}
		if found && f[11] > min(n, level/10+1) {
			item.Enabled = false
			continue
		}
		item.Enabled = f[4]&0x40000000 == 0
		item.Participating = true
	}
	return level, nil
}
func (s *State) RestoreStatus(items []*Item, defs *resource.Skills, sets []resource.Suit, r StatRules) (Status, error) {
	return s.restoreStatus(items, defs, sets, r, nil)
}

func (s *State) restoreStatus(items []*Item, defs *resource.Skills, sets []resource.Suit, r StatRules, source *Login) (Status, error) {
	if s.WhichType != 1 || defs == nil {
		return Status{}, ErrStatus
	}
	limit, err := prepareEquipment(s, items, defs)
	if err != nil {
		return Status{}, err
	}
	a, err := s.effective(limit)
	if err != nil {
		return Status{}, err
	}
	v := Status{LevelLimit: limit, Attributes: a, Values: r.Player.base(a), Tribe: s.Tribe, Modifiers: [18]int32{s.Luck, s.Fame, s.Charm, s.Critical, s.Counter, s.HitRate, s.Avoid, s.Poison, s.Sleep, s.Stone, s.Drunk, s.Confusion, s.Amnesia, s.Power, s.Dex, s.Intelligence}}
	if source != nil {
		v.Attributes, err = s.effectiveFrom(&source.State, source.Status.LevelLimit)
		if err != nil {
			return Status{}, err
		}
		copied := r.Player.base(v.Attributes)
		copy(v.Values[2:], copied[2:])
	}
	v.BaseRecovery = v.Values[6]
	v.equipment(items, r)
	s.AttribEarth, s.AttribWater, s.AttribFire, s.AttribWind = v.Elements[0], v.Elements[1], v.Elements[2], v.Elements[3]
	if err = v.suits(items, sets, r, &s.Luck, false); err != nil {
		return Status{}, err
	}
	if source != nil {
		v.substituteEquipment(source.Items, r)
	}
	v.Values[6] = max(0, v.Values[6])
	v.injury(s.Injury)
	s.HP = min(s.HP, v.Values[0])
	s.ForcePoint = min(s.ForcePoint, v.Values[1])
	s.BaseImageNumber = EquipmentImage(s.BaseBaseImageNumber, items)
	return v, nil
}

func EquipmentImage(base int32, items []*Item) int32 {
	kind := int32(-1)
	for _, i := range []int{2, 3} {
		if i < len(items) && items[i] != nil && items[i].Fields[3] != 7 && items[i].Fields[3] != -1 {
			if items[i].Enabled {
				kind = items[i].Fields[3]
			}
			break
		}
	}
	return weaponImage(base, kind)
}
