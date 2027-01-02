export function StudioSchematic() {
  return (
    <div className="studio-frame-wrap">
      <div className="studio-frame" role="img" aria-label="Illustrative layout schematic of the Horizon Studio editor interface">
        <div className="studio-titlebar">
          <div className="studio-dots" aria-hidden="true">
            <i />
            <i />
            <i />
          </div>
          <span>Horizon Studio — Horizon Engine 0.39.2</span>
          <span>OpenGL 3.3</span>
        </div>
        <div className="studio-menubar" aria-hidden="true">
          <span>File</span>
          <span>Edit</span>
          <span>Create</span>
          <span>Play</span>
          <span>Build</span>
          <span>View</span>
          <span>Help</span>
        </div>
        <div className="studio-toolbar" aria-hidden="true">
          <div className="studio-chips">
            <span className="studio-chip active">Move</span>
            <span className="studio-chip">Rotate</span>
            <span className="studio-chip">Scale</span>
            <span className="studio-chip">Global</span>
            <span className="studio-chip">Persp</span>
          </div>
          <div className="studio-chips">
            <span className="studio-chip active">PLAY (F5)</span>
            <span className="studio-chip">Export</span>
          </div>
        </div>
        <div className="studio-body" aria-hidden="true">
          <div className="studio-side">
            <div className="studio-side-title">Hierarchy</div>
            <div className="studio-tree-item">GameManager</div>
            <div className="studio-tree-item">SunLight</div>
            <div className="studio-tree-item">ArenaFloor</div>
            <div className="studio-tree-item selected">Player</div>
            <div className="studio-tree-item">Coin_1</div>
            <div className="studio-tree-item">Coin_2</div>
            <div className="studio-tree-item">Hazard_1</div>
          </div>
          <div className="studio-viewport">
            <div className="vp-sun" />
            <div className="vp-grid" />
            <div className="vp-hud">Scene View · PBR · Medium</div>
            <div className="vp-cube">
              <div className="vp-axis-x" />
              <div className="vp-axis-y" />
            </div>
          </div>
          <div className="studio-side right">
            <div className="studio-side-title">Inspector</div>
            <div className="studio-prop">
              <span>Name</span>
              <b>Player</b>
            </div>
            <div className="studio-prop">
              <span>Tag</span>
              <b>player</b>
            </div>
            <div className="studio-prop">
              <span>Pos</span>
              <b>0, 1.4, 5.5</b>
            </div>
            <div className="studio-prop">
              <span>Metal</span>
              <b>0.30</b>
            </div>
            <div className="studio-prop">
              <span>Rough</span>
              <b>0.35</b>
            </div>
            <div className="studio-prop">
              <span>Body</span>
              <b>Dynamic</b>
            </div>
            <div className="studio-prop">
              <span>Script</span>
              <b>PlayerController</b>
            </div>
          </div>
        </div>
        <div className="studio-drawer" aria-hidden="true">
          <span>Assets · Console · Profiler · C# Scripting · Build &amp; Export · Graphics</span>
          <span>sky_collector_cs.hscene · Undo: 2</span>
        </div>
      </div>
      <p className="studio-caption">
        Illustrative CSS interface schematic of Horizon Studio’s split-pane layout (not a captured application screenshot).
      </p>
    </div>
  );
}
