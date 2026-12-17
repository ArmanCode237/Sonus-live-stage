import { StrictMode } from 'react';
import { createRoot } from 'react-dom/client';
import { App } from './App';
import { engine } from './store/engine';
import { applyTheme } from './store/theme';
import { applyUiStyle } from './store/uiStyle';
import { installUiZoom } from './store/uiZoom';
import { signalNativeReadyWhenPainted } from './store/nativeReady';
import './styles/fonts.css';
import './styles/theme.css';
import './styles/components.css';
import './styles/views.css';
import './styles/pro-console.css';
import './styles/perform-polish.css';
import './styles/stage-buttons.css';
import './styles/synth-workspace.css';
import './browser/browser.css';
import './styles/hardware-finish.css';
import './styles/viewport-guard.css';
import './styles/value-readout.css';
import './styles/studio-redesign.css';
import './styles/controls.css';
import './styles/synth-rack.css';
import './styles/perform-v46.css';
import './styles/ui-fixes-v46.css';
import './styles/instrument-v49.css';
import './styles/hardware-v50.css';
import './styles/pigments-v51.css';
import './styles/lcd-v55.css';
import './styles/programs-v56.css';
import './styles/nav-colors-v58.css';
import './styles/fm-la-editors-v59.css';
import './styles/vintage/vintage-base.css';
import './styles/vintage/vintage-palette.css';

applyTheme();
applyUiStyle(); // v56: estilo de los controles (MODERNO / VINTAGE), aparte del tema de color
installUiZoom(); // escala (nativa o CSS) antes del primer pintado
engine.start();
createRoot(document.getElementById('root')!).render(<StrictMode><App /></StrictMode>);
signalNativeReadyWhenPainted(); // v54: la ventana nativa se muestra ya pintada (pantalla de carga)

