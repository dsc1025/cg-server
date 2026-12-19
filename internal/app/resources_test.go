package app

import (
	"github.com/dsc1025/cg-server/internal/resource"
	"io"
	"os"
	"path/filepath"
	"slices"
	"testing"
)

func TestRepositoryResources(t *testing.T) {
	t.Chdir("../..")
	loaded := false
	err := run([]string{"cg-server"}, io.Discard, func(s settings, _ io.Writer) error {
		loaded = true
		data, e := resource.Load(s.sources())
		if e != nil {
			return e
		}
		s.data = data
		t.Run("DungeonTemplates", func(t *testing.T) {
			count := len(data.Maps)
			for i, tpl := range []resource.DungeonTemplate{
				{Family: 0, Floor: 15101, X: 53, Y: 48},
				{Family: 0, Floor: 15102, X: 103, Y: 93},
				{Family: 1, Floor: 15201, X: 97, Y: 37},
				{Family: 2, Floor: 15301, X: 30, Y: 53},
			} {
				src := data.FindMap(resource.Location{Floor: uint32(tpl.Floor)})
				id := uint32(50 + i)
				result, ok := tpl.Generate(data, id, 22, 1, resource.Point{Location: resource.Location{Floor: 1000}, X: 2, Y: 3})
				if !ok || src == nil || result.Map == src || result.Map.ID != id || result.Map.Sequence != 22 || result.Map.Name != src.Name || len(data.Maps) != count {
					t.Fatal("clone", tpl)
				}
				m := result.Map
				if !slices.Equal(m.Tiles, src.Tiles) || !slices.Equal(m.Objects, src.Objects) || !slices.Equal(m.Encounters, src.Encounters) || !slices.Equal(m.Collision, src.Collision) || &m.Tiles[0] == &src.Tiles[0] || &m.Objects[0] == &src.Objects[0] {
					t.Fatal("layers", tpl)
				}
				if result.Warps[0].From.X != tpl.X || result.Warps[0].From.Y != tpl.Y || result.Warps[1].To != result.Warps[0].From {
					t.Fatal("warps", tpl)
				}
			}
		})
		t.Run("HouseRecovery", func(t *testing.T) { checkHouseRecovery(t, s) })
		t.Run("MailMaps", func(t *testing.T) {
			if !data.Walkable(resource.Location{Floor: 888}, 3, 3) || data.FindMap(resource.Location{Floor: 1539}) == nil {
				t.Fatal("mail waiting area or center missing")
			}
		})
		t.Run("NPCDefinitions", func(t *testing.T) { checkNPCDefinitions(t, data) })
		t.Run("NPCSources", func(t *testing.T) { checkNPCSources(t, data) })
		checkCreation(t, &server{cfg: s})
		checkEntry(t, s)
		t.Run("GMReload", func(t *testing.T) { checkGMReload(t, s) })
		t.Run("NPCSpawn", func(t *testing.T) { checkNPCSpawn(t, s) })
		t.Run("DungeonNPCs", func(t *testing.T) { checkDungeonNPCs(t, s) })
		t.Log("npc messages bad ships harbors login", data.BaseNPCCount, len(data.Messages), len(data.BadMessages), len(data.Travel.Ships), len(data.Travel.Harbors), len(data.Travel.Points))
		shop := false
		for _, n := range data.NPCs {
			if n.TypeName() == "Itemshop2" && n.Name == "商店" {
				shop = true
				break
			}
		}
		if !shop || data.BaseNPCCount == 0 || data.NPCs[0].TypeName() != "Warp" || data.NPCs[0].Fields[6] != 100 || len(data.Messages) == 0 || len(data.Travel.Ships) == 0 || len(data.Travel.Harbors) == 0 || len(data.Travel.Points) == 0 {
			t.Fatal("resource fields")
		}
		var groups [6]int
		for loc, m := range data.Maps {
			groups[loc.Group]++
			if data.FindMap(loc) != m || len(m.Encounters) != m.Width*m.Height {
				t.Fatal(loc)
			}
		}
		t.Log("maps", groups, "encounters", len(data.Encounters))
		if groups[0] == 0 || groups[4] == 0 {
			t.Fatal(groups)
		}
		en := data.Enemies
		t.Log("enemies", len(en.Bases), len(en.Enemies), len(en.Groups), len(en.Talks))
		if len(en.Groups) == 0 {
			t.Fatal("missing groups")
		}
		for _, g := range en.Groups {
			for slot, i := range g.Enemies {
				if i < 0 {
					continue
				}
				enemy := en.Enemies[i]
				if enemy.Fields[0] != g.Fields[3+slot] || en.Bases[enemy.Base].Fields[0] != enemy.Fields[1] {
					t.Fatal(g.Fields[0], slot)
				}
			}
		}
		unknown := map[int32]bool{}
		for _, rules := range en.AI {
			for _, rule := range rules {
				if rule.Condition < 0 {
					continue
				}
				switch rule.Action {
				case 7300, 7400, 15000, 16000, 15001, 15002:
					continue
				}
				if _, ok := data.Skills.ActionForTech(rule.Action); !ok {
					unknown[rule.Action] = true
				}
			}
		}
		t.Log("AI", len(en.AI), "unmapped action", unknown)
		items := data.Items
		t.Log("items", len(items.Templates), len(items.Auto))
		if len(items.Templates) == 0 || len(items.Auto) == 0 {
			t.Fatal("missing items")
		}
		for group, levels := range items.Buckets {
			for level, ids := range levels {
				for _, id := range ids {
					i, ok := items.Index[id]
					if !ok || items.Templates[i].Category(false) != group || items.Templates[i].Fields[11] != int32(level+1) {
						t.Fatal(id)
					}
				}
			}
		}
		c := data.Skills
		craft := data.Crafting
		t.Log("craft", len(craft.Recipes), len(craft.Materials), len(craft.Suits))
		if len(craft.Recipes) == 0 || len(craft.Materials) == 0 {
			t.Fatal("empty crafting")
		}
		for _, r := range craft.Recipes {
			if _, ok := c.SkillIndex[r.Fields[2]]; !ok && r.Fields[2] != -1 {
				t.Fatal("recipe skill", r.Fields)
			}
			for _, i := range []int{1, 4, 5, 6, 7, 8} {
				if _, ok := items.Index[r.Fields[i]]; !ok && r.Fields[i] != -1 {
					t.Fatal("recipe item", r.Fields)
				}
			}
		}
		t.Log("missing jobs, passive, groups", c.MissingJobs(), len(c.Passive), len(c.Groups))
		for group, ids := range c.Groups {
			for _, id := range ids {
				if _, ok := c.SkillIndex[id]; !ok || !c.InGroup(group, id) {
					t.Fatal(group, id)
				}
			}
		}
		t.Log(len(c.Jobs), len(c.Skills), len(c.Experience), len(c.Ancestry), len(c.Techs))
		if len(c.Jobs)*len(c.Skills)*len(c.Techs) == 0 || len(c.Ancestry) == 0 || len(c.Experience) == 0 {
			t.Fatal("empty skills")
		}
		for i, v := range c.Skills {
			for _, n := range v.Techs {
				if c.Techs[n].Skill != i || c.Techs[n].Fields[2] != v.Fields[0] {
					t.Fatal(i, n)
				}
			}
			for id := range c.JobIndex {
				want := v.Fields[3]
				if value, ok := v.Jobs[id]; ok {
					want = value
				}
				if v.Fields[0] >= 0 && c.SkillIndex[v.Fields[0]] == i && c.Limit(v.Fields[0], id) != want {
					t.Fatal(i, id)
				}
			}
		}
		for _, exp := range c.Experience {
			if len(exp) != int(s.runtime.SkillLevels) {
				t.Fatal("skill level count")
			}
		}
		if _, err := databaseConfig(s.setup); err != nil {
			return err
		}
		if _, err := networkConfig(s.setup); err != nil {
			return err
		}
		for _, key := range []string{"loginpointfile", "passivefile", "skillgroupfile", "itemmaterialextfile", "petstylefile"} {
			path := s.runtime.Paths[key]
			data, e := resource.ReadText(path)
			if e != nil {
				return e
			}
			if _, e := resource.ParseYAML(path, data); e != nil {
				return e
			}
		}
		return nil
	})
	if err != nil || !loaded {
		t.Fatal("resource initialization", err)
	}
}

func TestStartupPolicy(t *testing.T) {
	t.Chdir("../..")
	bad := filepath.Join(t.TempDir(), "bad")
	if err := os.WriteFile(bad, []byte{0}, 0600); err != nil {
		t.Fatal(err)
	}
	err := run([]string{"cg-server"}, io.Discard, func(s settings, _ io.Writer) error {
		src := s.sources()
		resolve := src.Path
		key := "jobsfile"
		src.Path = func(k string) string {
			if k == key {
				return bad
			}
			return resolve(k)
		}
		if d, e := resource.Load(src); e == nil || d != nil {
			t.Fatal("corrupt required resource")
		}
		key = "partyexplistfile"
		src.Enabled = func(k string) bool { return k == "usepartyexplist" }
		d, e := resource.Load(src)
		if e != nil {
			return e
		}
		if d.Available("enemyexplistfile") || d.Available(key) || d.Available("explistfile") {
			t.Fatal("experience switch")
		}
		key = "suitfile"
		d, e = resource.Load(src)
		if e != nil {
			return e
		}
		if d.Problem(key) == nil || d.Available(key) || !d.Available("jobsfile") || len(d.Directory("mapdir")) == 0 {
			t.Fatal("optional resource")
		}
		return nil
	})
	if err != nil {
		t.Fatal(err)
	}
}

func TestResourceReload(t *testing.T) {
	t.Chdir("../..")
	err := run([]string{"cg-server"}, io.Discard, func(s settings, _ io.Writer) error {
		var c resource.Catalog
		src := s.sources()
		if e := c.Reload(src); e != nil {
			return e
		}
		old := c.Current()
		path := src.Path
		for _, bad := range []string{"msgtxtfile", "techfile", "itemfile", "enemyfile", "mapdir", "houseroomfile"} {
			src.Path = func(k string) string {
				if k == bad {
					return ""
				}
				return path(k)
			}
			if c.Reload(src) == nil || c.Current() != old {
				t.Fatal(bad)
			}
		}
		if e := c.Reload(s.sources()); e != nil {
			return e
		}
		if old == c.Current() {
			t.Fatal("unchanged generation")
		}
		c.Close()
		c.Close()
		if c.Current() != nil || !old.Available("itemfile") {
			t.Fatal("invalid lifetime")
		}
		return nil
	})
	if err != nil {
		t.Fatal(err)
	}
}
