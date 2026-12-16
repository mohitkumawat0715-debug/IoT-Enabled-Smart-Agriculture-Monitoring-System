import React, { useState } from 'react';
import { LineChart, Line, XAxis, YAxis, Tooltip, ResponsiveContainer, CartesianGrid } from 'recharts';
import { MqttProvider, useMqtt } from './context/MqttContext';
import SensorCard from './components/SensorCard';
import ControlPanel from './components/ControlPanel';

function DashboardContent() {
  const { telemetry, history, isDeviceOffline, lastSeenMinutes, farmId } = useMqtt();
  const [lang, setLang] = useState('en');
  const hi = lang === 'hi';

  const soilStatus = telemetry
    ? telemetry.soilMoisture < 30
      ? { level: 'danger', label: hi ? 'सूखी मिट्टी' : 'Dry - Pump ON' }
      : telemetry.soilMoisture > 60
      ? { level: 'good', label: hi ? 'अच्छी नमी' : 'Wet' }
      : { level: 'good', label: hi ? 'सामान्य' : 'Optimal' }
    : null;

  const tempStatus = telemetry
    ? telemetry.temperature > 35
      ? { level: 'danger', label: hi ? 'अधिक गर्मी' : 'High Heat' }
      : { level: 'good', label: hi ? 'सामान्य' : 'Normal' }
    : null;

  return (
    <div className="min-h-screen bg-green-50 text-gray-900 pb-10">
      {/* Header */}
      <header className="bg-green-700 text-white px-4 py-4 shadow">
        <div className="max-w-5xl mx-auto flex items-center justify-between gap-2">
          <div>
            <h1 className="text-xl font-extrabold">🌱 {hi ? `स्मार्ट खेत #${farmId}` : `Smart Farm #${farmId}`}</h1>
            <p className="text-xs text-green-100">
              {telemetry ? `Battery: ${telemetry.battery}% | WiFi: ${telemetry.wifiRSSI} dBm` : 'Connecting to field node...'}
            </p>
          </div>
          <button
            onClick={() => setLang(hi ? 'en' : 'hi')}
            className="bg-white text-green-800 font-bold text-sm px-3 py-2 rounded-xl shadow-sm"
          >
            {hi ? 'English' : 'हिन्दी'}
          </button>
        </div>
      </header>

      <main className="max-w-5xl mx-auto px-3 pt-4 space-y-4">
        {/* Offline Banner (> 2 min no data) */}
        {isDeviceOffline && (
          <div className="bg-red-600 text-white font-bold text-center py-3 px-4 rounded-2xl shadow">
            ⚠️ DEVICE OFFLINE — {lastSeenMinutes ? `Last Seen: ${lastSeenMinutes} min ago` : 'Waiting for ESP32 signal...'}
          </div>
        )}

        {/* 4 Sensor Cards (Mobile-first 2x2 grid, works on 360px) */}
        <div className="grid grid-cols-2 md:grid-cols-4 gap-3">
          <SensorCard title={hi ? 'मिट्टी की नमी' : 'Soil Moisture'} value={telemetry?.soilMoisture} unit="%" icon="💧" status={soilStatus} />
          <SensorCard title={hi ? 'तापमान' : 'Temperature'} value={telemetry?.temperature} unit="°C" icon="🌡️" status={tempStatus} />
          <SensorCard title={hi ? 'आर्द्रता' : 'Humidity'} value={telemetry?.humidity} unit="%" icon="☁️" status={{ level: 'good', label: hi ? 'लाइव' : 'Live' }} />
          <SensorCard title={hi ? 'रोशनी' : 'Light Lux'} value={telemetry?.lightLux} unit="Lux" icon="☀️" status={{ level: 'good', label: hi ? 'लाइव' : 'Live' }} />
        </div>

        {/* Remote Control Panel */}
        <ControlPanel lang={lang} />

        {/* Live Recharts Graph */}
        <section className="bg-white rounded-2xl shadow-sm border border-green-200 p-4">
          <h2 className="text-lg font-bold text-green-900 mb-3">
            {hi ? 'लाइव सेंसर ग्राफ' : 'Live Sensor Trends'}
          </h2>
          <div className="h-60 w-full">
            <ResponsiveContainer width="100%" height="100%">
              <LineChart data={history}>
                <CartesianGrid strokeDasharray="3 3" />
                <XAxis dataKey="time" tick={{ fontSize: 11 }} />
                <YAxis tick={{ fontSize: 11 }} />
                <Tooltip />
                <Line type="monotone" dataKey="soil" stroke="#16a34a" strokeWidth={2.5} name="Soil %" dot={false} />
                <Line type="monotone" dataKey="temp" stroke="#dc2626" strokeWidth={2.5} name="Temp °C" dot={false} />
              </LineChart>
            </ResponsiveContainer>
          </div>
        </section>
      </main>
    </div>
  );
}

export default function App() {
  return (
    <MqttProvider>
      <DashboardContent />
    </MqttProvider>
  );
}
