package resource

import "errors"

type GuildText struct {
	Low, High int32
	Text      string
}
type GuildMonsters struct {
	Base                 map[int32][14]int32
	BaseCount, RankCount int
	Ranks                [][15]int32
	Items                [][11]int32
	Parameters           [2]int32
	Favorites            [][4]int32
	MissingItems         []int32
	Texts                map[int32][]GuildText
}

func (d *Data) guildTable(key string) error {
	g := &d.Guild
	var data [][]string
	rows(d.Raw(key), 1024, func(f []string) { data = append(data, f) })
	bad := errors.New("invalid guild monster table")
	switch key {
	case "guildmonsterfile":
		if len(data) == 0 {
			return bad
		}
		entries := map[int32][14]int32{}
		count := 0
		for _, f := range data {
			var v [14]int32
			columns(f, v[:])
			if v[0] < 0 || v[0] == 1<<31-1 {
				return bad
			}
			entries[v[0]] = v
			count = max(count, int(v[0])+1)
		}
		g.Base, g.BaseCount = entries, count
	case "guildmonsterrankfile":
		count := 1
		var entries [][15]int32
		for _, f := range data {
			var v [15]int32
			columns(f, v[:])
			count = max(count, int(v[0])+1)
			entries = append(entries, v)
		}
		if count > 1<<31-1 || count < len(entries) {
			return bad
		}
		g.Ranks, g.RankCount = entries, count
	case "guildmonsteritemfile":
		if len(data) == 0 {
			return bad
		}
		for _, f := range data {
			var v [11]int32
			columns(f, v[:])
			g.Items = append(g.Items, v)
		}
	case "guildmonsterfavoritefile":
		if len(data) < 2 {
			return bad
		}
		g.Parameters = [2]int32{decimal(data[0][0]), decimal(data[1][0])}
		for _, f := range data[2:] {
			var v [4]int32
			columns(f, v[:])
			g.Favorites = append(g.Favorites, v)
			for _, i := range []int{0, 3} {
				if i == 3 && v[i] == -1 {
					continue
				}
				if _, exists := d.Items.Index[v[i]]; !exists {
					g.MissingItems = append(g.MissingItems, v[i])
				}
			}
		}
	case "guildmonstertextfile":
		entries := map[int32][]GuildText{}
		for _, f := range data {
			var v [3]int32
			columns(f, v[:])
			if v[0] < 0 || v[0] >= 256 {
				return bad
			}
			var text string
			if len(f) > 3 {
				text = legacyPrefix(f[3], 63)
			}
			entries[v[0]] = append(entries[v[0]], GuildText{v[1], v[2], text})
		}
		g.Texts = entries
	}
	return nil
}
