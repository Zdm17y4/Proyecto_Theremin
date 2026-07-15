// =====================================================
// Theremin Digital – Controlador Bluetooth SPP
// Lab Sistemas Digitales – UNI
// =====================================================

document.addEventListener('deviceready', onDeviceReady, false);

// ---------- Estado global ----------
var btMacAddress = '';
var isConnected = false;

var currentOctave = '';
var currentTonality = '';

// ---------- Referencias DOM ----------
var statusEl;
var btnConnect;
var btnOctave3, btnOctave4, btnOctave5;
var selectTonality;
var btnSend;

// Nuevas referencias para Melodías Automáticas
var tabTone;
var tabMelody;
var toneControl;
var melodyControl;
var btnsMelody;
var btnStopMelody;

function onDeviceReady() {
  // Cachear elementos
  statusEl       = document.getElementById('connection-status');
  btnConnect     = document.getElementById('btn-connect');
  btnOctave3     = document.getElementById('btn-octave-3');
  btnOctave4     = document.getElementById('btn-octave-4');
  btnOctave5     = document.getElementById('btn-octave-5');
  selectTonality = document.getElementById('select-tonality');
  btnSend        = document.getElementById('btn-send');

  tabTone        = document.getElementById('tab-tone');
  tabMelody      = document.getElementById('tab-melody');
  toneControl    = document.getElementById('tone-control');
  melodyControl  = document.getElementById('melody-control');
  btnsMelody     = document.querySelectorAll('.btn-melody');
  btnStopMelody  = document.getElementById('btn-stop-melody');

  // Listeners
  btnConnect.addEventListener('click', handleConnect);
  btnOctave3.addEventListener('click', function () { selectOctave('O3', btnOctave3); });
  btnOctave4.addEventListener('click', function () { selectOctave('O4', btnOctave4); });
  btnOctave5.addEventListener('click', function () { selectOctave('O5', btnOctave5); });
  selectTonality.addEventListener('change', handleTonalityChange);
  btnSend.addEventListener('click', handleSend);

  // Listeners Pestañas
  tabTone.addEventListener('click', function() { switchTab('tone'); });
  tabMelody.addEventListener('click', function() { switchTab('melody'); });

  // Listeners Melodías
  for (var j = 0; j < btnsMelody.length; j++) {
    btnsMelody[j].addEventListener('click', function(e) {
      handleMelodySelection(e.currentTarget);
    });
  }
  btnStopMelody.addEventListener('click', handleStopMelody);
}

// ---------- Control de Pestañas ----------
function switchTab(tab) {
  if (tab === 'tone') {
    tabTone.classList.add('active');
    tabMelody.classList.remove('active');
    toneControl.classList.remove('d-none');
    melodyControl.classList.add('d-none');
  } else {
    tabTone.classList.remove('active');
    tabMelody.classList.add('active');
    toneControl.classList.add('d-none');
    melodyControl.classList.remove('d-none');
  }
}

// ---------- Control de Melodías ----------
function handleMelodySelection(btn) {
  // Remover active de todos los botones de melodía
  for (var i = 0; i < btnsMelody.length; i++) {
    btnsMelody[i].classList.remove('active');
  }
  // Activar botón clickeado
  btn.classList.add('active');
  
  // Enviar comando
  var cmd = btn.getAttribute('data-command');
  if (cmd) {
    sendCommand(cmd);
  }
}

function handleStopMelody() {
  for (var i = 0; i < btnsMelody.length; i++) {
    btnsMelody[i].classList.remove('active');
  }
  sendCommand('M0');
}

// ---------- Conexión Bluetooth ----------
function handleConnect() {
  if (isConnected) {
    // Desconectar
    bluetoothSerial.disconnect(
      function () {
        setStatus('Desconectado', 'disconnected');
        isConnected = false;
        btMacAddress = '';
        btnConnect.textContent = 'Conectar';
        btnConnect.classList.remove('connected-state');
      },
      function () {
        setStatus('Error al desconectar', 'error');
      }
    );
    return;
  }

  // Buscar dispositivos emparejados
  setStatus('Buscando...', 'disconnected');

  bluetoothSerial.list(
    function (devices) {
      // Buscar Themerin-UNI en la lista de emparejados
      var hc06 = null;
      for (var i = 0; i < devices.length; i++) {
        if (devices[i].name && (devices[i].name.indexOf('Themerin-UNI') !== -1 || devices[i].name.indexOf('HC-06') !== -1)) {
          hc06 = devices[i];
          break;
        }
      }

      if (!hc06) {
        setStatus('Themerin-UNI no encontrado en emparejados', 'error');
        return;
      }

      btMacAddress = hc06.address;
      setStatus('Conectando...', 'disconnected');

      bluetoothSerial.connect(
        btMacAddress,
        function () {
          // Éxito
          isConnected = true;
          setStatus('Conectado', 'connected');
          btnConnect.textContent = 'Desconectar';
          btnConnect.classList.add('connected-state');
        },
        function () {
          // Fallo
          isConnected = false;
          setStatus('Error de Conexión', 'error');
          btnConnect.textContent = 'Conectar';
          btnConnect.classList.remove('connected-state');
        }
      );
    },
    function (error) {
      setStatus('Error al listar: ' + JSON.stringify(error), 'error');
      alert("Error Bluetooth: " + JSON.stringify(error) + "\n\nPor favor, ve a Configuración > Aplicaciones > LabSistemasDigitales > Permisos y asegúrate de habilitar 'Dispositivos cercanos' y 'Ubicación'.");
    }
  );
}

// ---------- Envío de Octava ----------
function selectOctave(command, activeBtn) {
  // Actualizar UI (resaltar botón activo)
  var allBtns = document.querySelectorAll('.btn-octave');
  for (var i = 0; i < allBtns.length; i++) {
    allBtns[i].classList.remove('active');
  }
  activeBtn.classList.add('active');

  // Guardar estado
  currentOctave = command;
  checkSendButton();
}

// ---------- Envío de Tonalidad ----------
function handleTonalityChange() {
  currentTonality = selectTonality.value;
  checkSendButton();
}

// ---------- Validar botón Enviar ----------
function checkSendButton() {
  if (currentOctave || currentTonality) {
    btnSend.disabled = false;
  } else {
    btnSend.disabled = true;
  }
}

// ---------- Ejecutar Envío ----------
function handleSend() {
  var cmd = '';
  if (currentOctave) cmd += currentOctave;
  if (currentTonality) cmd += currentTonality;
  
  if (cmd) {
    sendCommand(cmd);
  }
}

// ---------- Enviar comando por Bluetooth ----------
function sendCommand(data) {
  if (!isConnected) {
    return;
  }

  bluetoothSerial.write(
    data,
    function () {
      // Enviado correctamente – sin acción adicional
    },
    function () {
      setStatus('Error al enviar', 'error');
    }
  );
}

// ---------- Actualizar estado visual ----------
function setStatus(text, stateClass) {
  statusEl.textContent = text;
  statusEl.className = 'status-value ' + stateClass;
}
