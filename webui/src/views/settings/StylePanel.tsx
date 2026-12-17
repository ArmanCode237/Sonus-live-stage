// v56 ESTILO DE INTERFAZ: the look of the controls, separate from the colour theme.
// One preset row (MODERNO / VINTAGE) and one switch per part, so the user can, for example,
// keep the vintage backgrounds and screens but go back to the modern knobs and faders.
import { Btn, Panel, Segmented } from '../../ui/controls';
import { applyUiStyle, setStylePart, STYLE_PARTS, stylePreset, uniformStyle, useUiStyle, type StyleLook } from '../../store/uiStyle';

const LOOKS: readonly { id: StyleLook; label: string }[] = [{ id: 'modern', label: 'MODERNO' }, { id: 'vintage', label: 'VINTAGE' }];

export function StylePanel() {
  const style = useUiStyle();
  const preset = stylePreset(style);
  return (
    <Panel title="ESTILO DE INTERFAZ" className="cfg-style">
      <div className="cfg-display__grid">
        <div className="cfg-display__row">
          <span className="live-safety__label">GENERAL</span>
          {LOOKS.map(l => (
            <Btn key={l.id} small led active={preset === l.id} onClick={() => applyUiStyle(uniformStyle(l.id))}
              title={l.id === 'modern' ? 'Todos los controles con el diseño actual' : 'Todos los controles con aspecto de hardware de los 80/90'}>{l.label}</Btn>
          ))}
          <span className="hint">{preset === 'custom' ? 'PERSONALIZADO: cada parte usa su propio estilo.'
            : 'Cambia solo el aspecto de los controles; el color lo define el TEMA (STAGE / STUDIO DARK).'}</span>
        </div>
        <div className="cfg-style__parts">
          {STYLE_PARTS.map(p => (
            <div key={p.id} className="cfg-style__part" title={p.hint}>
              <span className="cfg-style__name">{p.label}</span>
              <Segmented label={`Estilo: ${p.label}`} options={LOOKS.map(l => l.label)}
                value={LOOKS.findIndex(l => l.id === style[p.id])} onChange={i => setStylePart(p.id, LOOKS[i].id)} />
              <span className="hint">{p.hint}</span>
            </div>
          ))}
        </div>
        <p className="hint">Se guarda solo en este equipo y no cambia sonidos, programas ni mapeos.</p>
      </div>
    </Panel>
  );
}
