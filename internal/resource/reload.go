package resource

import "errors"

func (d *Data) ReloadTable(s Sources, key string) (int, error) {
	pending := Data{files: make(map[string][]byte)}
	switch key {
	case "techareafile", "msgtxtfile", "badmsgtxtfile", "suitfile", "headcoverlistfile", "explistfile", "enemyexplistfile", "partyexplistfile", "enemyaifile", "rssfile", "geneboxratefile":
	default:
		return 0, errors.New("unsupported resource table")
	}
	if err := pending.read(key, s.Path(key)); err != nil {
		return 0, err
	}
	raw := pending.Raw(key)
	count := 0
	switch key {
	case "techareafile":
		const stored = "tech_areafile"
		if err := pending.read(stored, s.Path(stored)); err != nil {
			return 0, err
		}
		pending.loadAreas()
		d.Areas = pending.Areas
		d.savedAreas = d.dynamicAreas()
		delete(d.files, stored)
		delete(d.degraded, stored)
		count = len(d.Areas)
	case "msgtxtfile":
		d.Messages = parseMessages(raw, false)
		count = len(d.Messages)
	case "badmsgtxtfile":
		d.BadMessages = parseMessages(raw, true)
		count = len(d.BadMessages)
	case "suitfile":
		if d.Crafting == nil || d.Items == nil {
			return 0, errors.New("item catalog unavailable")
		}
		pending.Items = d.Items
		pending.Crafting = new(Crafting)
		pending.loadSuits()
		d.Crafting.Suits = pending.Crafting.Suits
		count = len(d.Crafting.Suits)
	case "headcoverlistfile":
		d.Appearance.Covers = parseCovers(raw)
		count = len(d.Appearance.Covers)
	case "explistfile", "enemyexplistfile", "partyexplistfile":
		p := pending.progression(Sources{Enabled: s.Enabled})
		switch key {
		case "explistfile":
			d.Progression.Player = p.Player
			count = len(p.Player)
		case "enemyexplistfile":
			d.Progression.Enemy = p.Enemy
			count = len(p.Enemy)
		case "partyexplistfile":
			d.Progression.Party = p.Party
			count = len(p.Party)
		}
	case "enemyaifile":
		if d.Enemies == nil {
			return 0, errors.New("enemy catalog unavailable")
		}
		d.Enemies.AI = parseAI(raw)
		count = len(d.Enemies.AI)
	case "rssfile":
		d.RSS = parseRSS(raw)
		count = len(d.RSS)
	case "geneboxratefile":
		d.GeneRates = geneRates(raw)
		count = len(d.GeneRates)
	}
	if d.files == nil {
		d.files = make(map[string][]byte)
	}
	for k, b := range pending.files {
		d.files[k] = b
	}
	delete(d.degraded, key)
	return count, nil
}
