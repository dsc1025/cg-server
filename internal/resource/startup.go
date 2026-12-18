package resource

import (
	"bytes"
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"strings"
)

type Sources struct {
	ProfileVersion, AboutVersion int32
	RebirthLevels                int
	Slots                        uint16
	HouseCapacity                int
	SkillLevels                  int
	DungeonLimit                 int32
	Path                         func(string) string
	Enabled                      func(string) bool
}
type Data struct {
	savedAreas                  []Area
	GeneRates                   GeneRates
	RSS                         RSS
	NPCs                        []NPC
	BaseNPCCount                int
	Travel                      Travel
	Profile, About              Categories
	MailImpossible, MailMistake MailRules
	Guild                       GuildMonsters
	Growth                      Growth
	Appearance                  Appearance
	Progression                 Progression
	Messages, BadMessages       Messages
	Auxiliary
	Maps        Maps
	Encounters  []Encounter
	Dungeon     DungeonData
	Enemies     *Enemies
	Crafting    *Crafting
	Items       *Items
	Skills      *Skills
	Dungeons    *ActiveDungeons
	tiles       Tiles
	files       map[string][]byte
	directories map[string][]string
	degraded    map[string]error
}

func (d *Data) Raw(key string) string         { return string(d.files[key]) }
func (d *Data) Available(key string) bool     { _, ok := d.files[key]; return ok }
func (d *Data) Problem(key string) error      { return d.degraded[key] }
func (d *Data) Directory(key string) []string { return append([]string(nil), d.directories[key]...) }

type group struct {
	keys, flag string
	optional   bool
}

var startup = []group{
	{keys: "msgtxtfile badmsgtxtfile jobsfile skillfile skillexpfile jobs_ancestryfile skilllvfile techfile skillgroupfile passivefile"},
	{keys: "itemfile itemautofile itemrecipefile itemmaterialfile itemmaterialextfile"},
	{keys: "enemybasefile petstylefile enemyfile groupfile enemyaifile enemymsgfile titlenamefile titleconfigfile"},
	{keys: "suitfile", optional: true},
	{keys: "morphfile morphpuk2file guisefile rssfile shipfile harborfile tobossnpcfile petmailimpossiblefile petmailmistakefile geneboxratefile"},
	{"explistfile", "useexplist", true},
	{"enemyexplistfile partyexplistfile", "usepartyexplist", true},
	{keys: "rebirthfile", optional: true}, {keys: "battlerebirthfile", optional: true},
	{keys: "guildmonsterfile guildmonsterrankfile guildmonsteritemfile guildmonsterfavoritefile guildmonstertextfile", optional: true},
	{keys: "profilelist aboutlist"},
	{"headcoverlistfile headgear", "useheadcoverlist", true},
	{keys: "debuggerfile loginpointfile ridepetfile"},
	{keys: "itemlimitfile", optional: true},
	{keys: "maptilefile dungeonconffile mapdir materialmapdir encountfile techareafile tech_areafile borderfile maketimefile effectfile npcfile dungeonnpcfile warpfile houseroomfile"},
}

func Load(s Sources) (*Data, error) {
	if s.DungeonLimit < 0 {
		return nil, errors.New("negative autodungeonnum")
	}
	d := &Data{Maps: make(Maps), Dungeons: newActive(s.DungeonLimit), files: make(map[string][]byte), directories: make(map[string][]string), degraded: make(map[string]error)}
	for _, g := range startup {
		if g.flag != "" && !s.Enabled(g.flag) {
			continue
		}
		keys := strings.Fields(g.keys)
		for _, key := range keys {
			path := s.Path(key)
			if key == "headgear" {
				path = "data/headgear.yml"
			}
			e := d.read(key, path)
			if e == nil && strings.HasPrefix(key, "guildmonster") {
				e = d.guildTable(key)
				if e != nil {
					delete(d.files, key)
				}
			}
			if e == nil {
				switch key {
				case "rssfile":
					d.RSS = parseRSS(d.Raw(key))
				case "geneboxratefile":
					d.GeneRates = geneRates(d.Raw(key))
				case "shipfile":
					e = d.Travel.ships(d.Raw(key))
				case "harborfile":
					e = d.Travel.harbors(d.Raw(key))
				case "tobossnpcfile":
					d.Travel.bosses(d.Raw(key))
				case "loginpointfile":
					d.Travel.Points, e = loginPoints(d.files[key])
				case "profilelist":
					d.Profile = categories(d.Raw(key), s.ProfileVersion)
				case "aboutlist":
					d.About = categories(d.Raw(key), s.AboutVersion)
				case "petmailimpossiblefile":
					d.MailImpossible = mailRules(d.Raw(key))
				case "petmailmistakefile":
					d.MailMistake = mailRules(d.Raw(key))
				case "msgtxtfile":
					d.Messages = parseMessages(d.Raw(key), false)
				case "badmsgtxtfile":
					d.BadMessages = parseMessages(d.Raw(key), true)
				case "houseroomfile":
					e = d.loadAux(s)
				case "mapdir":
					e = d.loadMaps(0, key)
				case "materialmapdir":
					e = d.loadMaps(4, key)
				case "encountfile":
					e = d.bindEncounters()
				case "enemymsgfile":
					e = d.loadEnemies()
				case "itemmaterialextfile":
					e = d.loadCrafting()
				case "suitfile":
					d.loadSuits()
				case "itemlimitfile":
					d.Crafting.loadLimits(d.Raw(key))
				}
			}
			if e == nil && key == "passivefile" {
				e = d.loadSkills(s.SkillLevels)
			}
			if e == nil && key == "itemautofile" {
				e = d.loadItems()
			}
			if e != nil {
				if !g.optional {
					return nil, fmt.Errorf("%s (%s): %w", key, path, e)
				}
				d.degraded[key] = e
				if g.flag != "" {
					for _, k := range keys {
						delete(d.files, k)
					}
				}
				break
			}
		}
	}
	if s.RebirthLevels < 0 || s.RebirthLevels > 30 {
		return nil, errors.New("invalid rebirth levels")
	}
	d.Progression = d.progression(s)
	d.Appearance = d.appearance()
	d.Growth = d.growth()
	d.savedAreas = d.dynamicAreas()
	return d, nil
}
func (d *Data) read(key, path string) error {
	if key == "mapdir" || key == "materialmapdir" {
		return filepath.WalkDir(path, func(p string, entry os.DirEntry, err error) error {
			if err != nil {
				return err
			}
			if entry.Type().IsRegular() {
				d.directories[key] = append(d.directories[key], p)
			}
			return nil
		})
	}
	stored := key == "tech_areafile" || key == "dungeonnpcfile"
	charset := Auto
	switch key {
	case "loginpointfile", "petstylefile", "skillgroupfile", "passivefile", "itemmaterialextfile", "headgear":
		charset = YAMLCharset(key)
	}
	var b []byte
	var e error
	if key == "npcfile" || key == "shipfile" || key == "profilelist" || key == "aboutlist" || key == "titlenamefile" || key == "badmsgtxtfile" || key == "msgtxtfile" || key == "jobsfile" || key == "skillfile" || key == "techfile" || key == "itemfile" || key == "enemybasefile" || key == "enemyfile" || key == "dungeonconffile" {
		b, e = ReadText(path, Auto)
	} else if charset == Auto {
		b, e = os.ReadFile(path)
	} else {
		b, e = ReadText(path, charset)
	}
	if stored && errors.Is(e, os.ErrNotExist) {
		return nil
	}
	if e != nil {
		return e
	}
	if bytes.IndexByte(b, 0) >= 0 {
		return errors.New("embedded NUL")
	}
	if charset != Auto {
		if _, e = ParseYAML(path, b); e != nil {
			return e
		}
	}
	if key == "maptilefile" {
		d.tiles = ParseTiles(string(b))
	}
	switch key {
	case "dungeonconffile":
		if e = d.loadDungeons(string(b)); e != nil {
			return e
		}
	case "maketimefile":
		d.Dungeon.Times = parseTimes(string(b))
	case "borderfile":
		d.Dungeon.Borders = parseBorders(string(b))
	case "npcfile", "dungeonnpcfile":
		d.Dungeons.load(string(b), true)
		if key == "npcfile" {
			d.NPCs = d.Dungeons.NPCs(0, DungeonKey{})
			d.BaseNPCCount = len(d.NPCs)
		} else {
			d.NPCs = d.Dungeons.NPCs(0, DungeonKey{})
		}
	case "encountfile":
		d.Dungeons.load(string(b), false)
	}
	d.files[key] = b
	return nil
}
