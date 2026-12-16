import React, { createContext, useContext, useEffect, useState, useCallback, useRef } from 'react';
import mqtt from 'mqtt';

const MqttContext = createContext(null);

const FARM_ID = import.meta.env.VITE_FARM_ID || '001';
const MQTT_URL = import.meta.env.VITE_MQTT_URL || 'wss://broker.hivemq.com:8884/mqtt';
const TOPIC_SENSORS = `farm/${FARM_ID}/sensors`;
const TOPIC_CONTROL = `farm/${FARM_ID}/control`;
const TOPIC_STATUS  = `farm/${FARM_ID}/status`;

export function MqttProvider({ children }) {
  const clientRef = useRef(null);
  const [brokerConnected, setBrokerConnected] = useState(false);
  const [telemetry, setTelemetry] = useState(null);
  const [history, setHistory] = useState([]);
  const [lastSeen, setLastSeen] = useState(null);
  const [nowMs, setNowMs] = useState(Date.now());
  const [controlState, setControlState] = useState({
    pump: 'OFF',
    fan: 'OFF',
    light: 'OFF',
    mode: 'AUTO',
  });

  // Update clock every 10s so "DEVICE OFFLINE - Last Seen: X min ago" stays accurate
  useEffect(() => {
    const timer = setInterval(() => setNowMs(Date.now()), 10000);
    return () => clearInterval(timer);
  }, []);

  useEffect(() => {
    const options = {
      clientId: `agri-web-${Math.random().toString(16).slice(2, 8)}`,
      clean: true,
      reconnectPeriod: 3000,
      keepalive: 60,
    };
    if (import.meta.env.VITE_MQTT_USERNAME) {
      options.username = import.meta.env.VITE_MQTT_USERNAME;
      options.password = import.meta.env.VITE_MQTT_PASSWORD;
    }

    const client = mqtt.connect(MQTT_URL, options);
    clientRef.current = client;

    client.on('connect', () => {
      setBrokerConnected(true);
      client.subscribe([TOPIC_SENSORS, TOPIC_STATUS], { qos: 1 });
    });

    client.on('close', () => setBrokerConnected(false));

    client.on('message', (topic, message) => {
      try {
        const data = JSON.parse(message.toString());
        if (topic === TOPIC_SENSORS) {
          setTelemetry(data);
          setLastSeen(Date.now());
          setControlState((prev) => ({
            ...prev,
            pump: data.pumpStatus || prev.pump,
            fan: data.fanStatus || prev.fan,
          }));
          setHistory((prev) => [
            ...prev.slice(-29),
            {
              time: new Date().toLocaleTimeString([], { hour: '2-digit', minute: '2-digit', second: '2-digit' }),
              soil: data.soilMoisture,
              temp: data.temperature,
              hum: data.humidity,
            },
          ]);
        } else if (topic === TOPIC_STATUS && data.pump) {
          setControlState((prev) => ({
            ...prev,
            pump: data.pump,
            fan: data.fan ?? prev.fan,
            light: data.light ?? prev.light,
            mode: data.mode ?? prev.mode,
          }));
        }
      } catch (err) {
        console.error('MQTT JSON parse error:', err);
      }
    });

    return () => client.end(true);
  }, []);

  const sendControl = useCallback((patch) => {
    setControlState((prev) => {
      const next = { ...prev, ...patch };
      if (clientRef.current && clientRef.current.connected) {
        clientRef.current.publish(TOPIC_CONTROL, JSON.stringify(next), { qos: 1 });
      }
      return next;
    });
  }, []);

  const offlineSeconds = lastSeen ? Math.floor((nowMs - lastSeen) / 1000) : null;
  const isDeviceOffline = !lastSeen || offlineSeconds > 120;
  const lastSeenMinutes = offlineSeconds !== null ? Math.max(1, Math.floor(offlineSeconds / 60)) : null;

  return (
    <MqttContext.Provider
      value={{
        brokerConnected,
        telemetry,
        history,
        controlState,
        sendControl,
        isDeviceOffline,
        lastSeenMinutes,
        farmId: FARM_ID,
      }}
    >
      {children}
    </MqttContext.Provider>
  );
}

export const useMqtt = () => useContext(MqttContext);
