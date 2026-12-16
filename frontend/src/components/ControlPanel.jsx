import React from 'react';
import { useMqtt } from '../context/MqttContext';

export default function ControlPanel({ lang }) {
  const { controlState, sendControl } = useMqtt();
  const hi = lang === 'hi';

  const toggle = (key) => {
    const nextVal = controlState[key] === 'ON' ? 'OFF' : 'ON';
    sendControl({ [key]: nextVal, mode: 'MANUAL' });
  };

  const toggleMode = () => {
    sendControl({ mode: controlState.mode === 'AUTO' ? 'MANUAL' : 'AUTO' });
  };

  const emergencyStop = () => {
    sendControl({ pump: 'OFF', fan: 'OFF', light: 'OFF', mode: 'MANUAL' });
  };

  const btnClass = (isOn) =>
    `w-full py-4 px-4 rounded-2xl text-lg font-bold shadow transition active:scale-95 ${
      isOn ? 'bg-green-600 text-white' : 'bg-gray-100 text-gray-800 border border-gray-300'
    }`;

  return (
    <section className="bg-white rounded-2xl shadow-sm border border-green-200 p-4 space-y-4">
      <div className="flex items-center justify-between">
        <h2 className="text-lg font-bold text-green-900">
          {hi ? 'रिमोट कंट्रोल (पंप और पंखा)' : 'Remote Actuator Controls'}
        </h2>
        <button
          onClick={toggleMode}
          className={`px-4 py-2 rounded-xl text-sm font-bold ${
            controlState.mode === 'AUTO' ? 'bg-green-100 text-green-800' : 'bg-amber-100 text-amber-800'
          }`}
        >
          {hi ? 'मोड:' : 'Mode:'} {controlState.mode}
        </button>
      </div>

      <div className="grid grid-cols-1 sm:grid-cols-3 gap-3">
        <button onClick={() => toggle('pump')} className={btnClass(controlState.pump === 'ON')}>
          💧 {hi ? 'पानी का पंप' : 'Water Pump'}: {controlState.pump}
        </button>
        <button onClick={() => toggle('fan')} className={btnClass(controlState.fan === 'ON')}>
          🌀 {hi ? 'पंखा' : 'Exhaust Fan'}: {controlState.fan}
        </button>
        <button onClick={() => toggle('light')} className={btnClass(controlState.light === 'ON')}>
          💡 {hi ? 'लाइट' : 'Grow Light'}: {controlState.light}
        </button>
      </div>

      <button
        onClick={emergencyStop}
        className="w-full py-4 rounded-2xl bg-red-600 hover:bg-red-700 text-white text-lg font-extrabold tracking-wide shadow"
      >
        🛑 {hi ? 'इमरजेंसी — सब बंद करें (STOP ALL)' : 'EMERGENCY STOP ALL'}
      </button>
    </section>
  );
}
