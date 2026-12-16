import React from 'react';

export default function SensorCard({ title, value, unit, status, icon }) {
  const badgeColors = {
    good: 'bg-green-100 text-green-800 border-green-300',
    warn: 'bg-amber-100 text-amber-800 border-amber-300',
    danger: 'bg-red-100 text-red-800 border-red-300',
  };

  return (
    <div className="bg-white rounded-2xl shadow-sm border border-green-200 p-4 flex flex-col justify-between">
      <div className="flex items-center justify-between mb-2">
        <span className="text-sm font-semibold text-gray-600">{title}</span>
        <span className="text-xl">{icon}</span>
      </div>
      <div className="flex items-baseline gap-1 my-1">
        <span className="text-3xl font-extrabold text-gray-900">
          {value !== null && value !== undefined ? value : '--'}
        </span>
        <span className="text-sm font-medium text-gray-500">{unit}</span>
      </div>
      {status && (
        <span className={`mt-2 inline-block text-xs font-bold px-2.5 py-1 rounded-full border w-fit ${badgeColors[status.level] || badgeColors.good}`}>
          {status.label}
        </span>
      )}
    </div>
  );
}
