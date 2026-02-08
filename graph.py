import pandas as pd
import matplotlib.pyplot as plt

try:
    df = pd.read_csv('hll_results.csv')
except FileNotFoundError:
    print("Ошибка: Файл 'hll_results.csv' не найден. Сначала запустите C++ программу.")
    exit()
plt.style.use('ggplot')
plt.figure(figsize=(10, 6))
run_0 = df[df['RunID'] == 0]
plt.plot(run_0['TrueCount'], run_0['TrueCount'], 
         linestyle='--', color='gray', linewidth=2, label='Истинное значение ($F_t^0$)')
plt.plot(run_0['TrueCount'], run_0['Estimate'], 
         marker='o', markersize=4, color='tab:blue', label='Оценка HyperLogLog ($N_t$)')

plt.title('График №1: Точность оценки (один запуск)')
plt.xlabel('Количество уникальных элементов ($F_t^0$)')
plt.ylabel('Оценка алгоритма ($N_t$)')
plt.legend()
plt.grid(True)
plt.savefig('plot_comparison.png', dpi=300)
print("График №1 сохранен как 'plot_comparison.png'")
plt.figure(figsize=(10, 6))
stats = df.groupby('StepPercent').agg({
    'TrueCount': 'mean',
    'Estimate': ['mean', 'std']
})
x = stats['TrueCount']['mean']
mean_est = stats['Estimate']['mean']
std_dev = stats['Estimate']['std']
plt.fill_between(x, mean_est - std_dev, mean_est + std_dev, 
                 color='tab:green', alpha=0.3, label='Область неопределенности ($E \pm \sigma$)')
plt.plot(x, mean_est, color='tab:green', linewidth=2, label='Средняя оценка $E(N_t)$')
plt.plot(x, x, linestyle='--', color='black', alpha=0.5, label='Истинное значение')
m = 4096
theoretical_error = 1.04 / (m ** 0.5)

plt.title('График №2: Статистическая стабильность алгоритма (50 запусков)')
plt.xlabel('Количество уникальных элементов ($F_t^0$)')
plt.ylabel('Оценка ($N_t$)')
plt.legend()
plt.grid(True)
plt.savefig('plot_statistics.png', dpi=300)
print("График №2 сохранен как 'plot_statistics.png'")

plt.show()
