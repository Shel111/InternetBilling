using System.Globalization;
namespace InternetBilling;

internal partial class MainForm : Form
{
    private readonly Billing db;
    private List<string[]> tariffs = new(), persons = new(), operations = new();
    private static readonly string[] Kinds = { "Месяц", "Час", "Гигабайт" };
    private static string Date(DateTimePicker picker) =>
        picker.Value.ToString("yyyy-MM-dd",CultureInfo.InvariantCulture);
    private static long Units(NumericUpDown n) => decimal.ToInt64(decimal.Round(n.Value*100,0,MidpointRounding.AwayFromZero));

    internal MainForm(Billing source) {
        db=source;
        InitializeComponent();
        Columns(people,"Счёт","ФИО","Тариф","Баланс, ₽","Статус","Телефон","Адрес","Регистрация");
        Columns(plans,"Код","Название","Мбит/с","Ставка, ₽","Единица","Статус");
        Columns(history,"Дата и время","Счёт","Операция","Сумма, ₽","Остаток, ₽","Месяц","Пояснение");
        Columns(report,"Счёт","ФИО","Платежи, ₽","Начислено, ₽","Баланс, ₽","Статус");
        history.Columns[0].FillWeight=160;
        history.Columns[6].FillWeight=220;
        people.Columns[1].FillWeight=150;
        typeFilter.Items.AddRange(new[] {"Все операции","Платёж","Начисление"});
        typeFilter.SelectedIndex=0;
        fromDate.Value=DateTime.Today.AddDays(-13);
        toDate.Value=DateTime.Today;
        reload.Click+=(_,_)=>Run(RefreshAll);
        addPlan.Click+=(_,_)=>Run(()=>EditPlan(false));
        editPlan.Click+=(_,_)=>Run(()=>EditPlan(true));
        archive.Click+=(_,_)=>Run(Archive);
        addPerson.Click+=(_,_)=>Run(()=>EditPerson(false));
        editPerson.Click+=(_,_)=>Run(()=>EditPerson(true));
        pay.Click+=(_,_)=>Run(Pay);
        charge.Click+=(_,_)=>Run(Charge);
        batch.Click+=(_,_)=>Run(Batch);
        search.TextChanged+=(_,_)=>ShowPeople();
        typeFilter.SelectedIndexChanged+=(_,_)=>ShowHistory();
        accountFilter.TextChanged+=(_,_)=>ShowHistory();
        fromDate.ValueChanged+=(_,_)=>Run(ShowReport);
        toDate.ValueChanged+=(_,_)=>Run(ShowReport);
        exportCsv.Click+=(_,_)=>Run(Export);
        RefreshAll();
    }

    private static void Columns(DataGridView grid,params string[] titles) {
        grid.ColumnHeadersHeightSizeMode=DataGridViewColumnHeadersHeightSizeMode.AutoSize;
        grid.RowTemplate.Height=32;
        grid.AlternatingRowsDefaultCellStyle.BackColor=Color.FromArgb(242,248,248);
        grid.DefaultCellStyle.SelectionBackColor=Color.FromArgb(22,108,111);
        foreach(var title in titles) grid.Columns.Add(title,title);
    }
    private void Run(Action action) {
        try { action(); }
        catch(Exception ex) { MessageBox.Show(this,ex.Message,"Биллинг",MessageBoxButtons.OK,MessageBoxIcon.Warning); }
    }
    private static string[] Selected(DataGridView grid) =>
        grid.CurrentRow?.Tag as string[] ?? throw new InvalidOperationException("Сначала выберите строку.");
    private static void Insert(DataGridView grid,string[] source,params string[] cells) {
        var row=new DataGridViewRow { Tag=source };
        row.CreateCells(grid,cells);
        grid.Rows.Add(row);
    }
    private void RefreshAll() {
        tariffs=db.Rows(0);
        persons=db.Rows(1);
        operations=db.Rows(2);
        plans.Rows.Clear();
        foreach(var t in tariffs)
            Insert(plans,t,t[0],t[1],t[2],(long.Parse(t[3])/100m).ToString("F2"),Kinds[int.Parse(t[4])],t[5]=="1"?"Архив":"Доступен");
        ShowPeople();
        ShowHistory();
        ShowReport();
        notice.Text=tariffs.Count==0?"Для начала добавьте тариф на вкладке «Тарифы».":$"Абонентов: {persons.Count}     Тарифов: {tariffs.Count}     Операций: {operations.Count}";
    }
    private void ShowPeople() {
        people.Rows.Clear();
        foreach(var s in persons) {
            var term=search.Text.Trim();
            if(!s[0].Contains(term,StringComparison.OrdinalIgnoreCase) && !s[1].Contains(term,StringComparison.OrdinalIgnoreCase)) continue;
            var plan=tariffs.First(t=>t[0]==s[2]);
            Insert(people,s,s[0],s[1],plan[1],s[3],s[4],s[5],s[6],s[7]);
        }
    }
    private void ShowHistory() {
        history.Rows.Clear();
        foreach(var o in operations)
            if(o[1].Contains(accountFilter.Text.Trim()) && (typeFilter.SelectedIndex==0 || o[2]==typeFilter.Text))
                Insert(history,o,o[0].Replace("T"," "),o[1],o[2],o[3],o[4],o[5],o[6]);
    }
    private void ShowReport() {
        report.Rows.Clear();
        exportCsv.Enabled=false;
        totals.Text="Проверьте границы периода.";
        if(fromDate.Value.Date>toDate.Value.Date) return;
        var rows=db.Rows(3,Date(fromDate),Date(toDate));
        var s=rows[0];
        totals.Text=$"Поступило: {s[0]} ₽      Начислено: {s[1]} ₽      Текущий долг: {s[2]} ₽      Заблокировано: {s[3]}";
        foreach(var row in rows.Skip(1)) Insert(report,row,row);
        exportCsv.Enabled=rows.Count>1;
    }
    private void Changed(string message) {
        try { RefreshAll(); notice.Text=message; }
        catch(Exception e) { notice.Text="Запись сохранена. Ошибка обновления: "+e.Message; }
    }
    private void Submit(Form dialog,Button save,Action write) {
        save.Click+=(_,_)=>Run(()=>{write();dialog.DialogResult=DialogResult.OK;});
        if(dialog.ShowDialog(this)==DialogResult.OK) Changed("Данные сохранены.");
    }
    private bool Confirm(string message) => MessageBox.Show(this,message,"Подтверждение",
        MessageBoxButtons.YesNo,MessageBoxIcon.Question,MessageBoxDefaultButton.Button2)==DialogResult.Yes;
    private void EditPlan(bool edit) {
        var old=edit?Selected(plans):null;
        using var form=new PlanForm();
        form.kind.Items.AddRange(Kinds);
        form.kind.SelectedIndex=0;
        if(old!=null) {
            form.planName.Text=old[1];
            form.speed.Maximum=Math.Max(form.speed.Maximum,int.Parse(old[2]));
            form.speed.Value=int.Parse(old[2]);
            form.rate.Value=long.Parse(old[3])/100m;
            form.kind.SelectedIndex=int.Parse(old[4]);
        }
        Submit(form,form.save,()=>db.Plan(old==null?0:int.Parse(old[0]),form.planName.Text,
            (int)form.speed.Value,Units(form.rate),form.kind.SelectedIndex,old?[5]=="1"));
    }
    private void Archive() {
        var p=Selected(plans);
        if(!Confirm((p[5]=="1"?"Вернуть из архива ":"Перенести в архив ")+p[1]+"?")) return;
        db.Plan(int.Parse(p[0]),p[1],int.Parse(p[2]),long.Parse(p[3]),int.Parse(p[4]),p[5]!="1");
        Changed("Статус тарифа изменён.");
    }
    private void EditPerson(bool edit) {
        var old=edit?Selected(people):null;
        var choices=tariffs.Where(t=>t[5]=="0" || t[0]==old?[2]).ToList();
        if(choices.Count==0) throw new InvalidOperationException("Добавьте доступный тариф.");
        using var form=new PersonForm();
        form.tariff.Items.AddRange(choices.Select(t=>t[1]).ToArray());
        form.tariff.SelectedIndex=0;
        if(old!=null) {
            form.account.Text=old[0];
            form.account.ReadOnly=true;
            form.personName.Text=old[1];
            form.tariff.SelectedIndex=choices.FindIndex(t=>t[0]==old[2]);
            form.phone.Text=old[5];
            form.address.Text=old[6];
        }
        Submit(form,form.save,()=>db.Person(form.account.Text,form.personName.Text,
            int.Parse(choices[form.tariff.SelectedIndex][0]),form.phone.Text,form.address.Text,edit));
    }
    private void Pay() {
        var s=Selected(people);
        using var f=new PaymentForm();
        f.account.Text=s[0]+" · "+s[1];
        f.method.Items.AddRange(new[]{"Наличные","Банковская карта","Перевод"});
        f.method.SelectedIndex=0;
        f.save.Click+=(_,_)=>Run(()=>{
            if(!Confirm($"Зачислить {f.amount.Value:F2} ₽ на счёт {s[0]}?")) return;
            db.Pay(s[0],Units(f.amount),f.method.Text);
            f.DialogResult=DialogResult.OK;
        });
        if(f.ShowDialog(this)==DialogResult.OK) Changed("Платёж зачислен.");
    }
    private void Charge() {
        var s=Selected(people);
        var t=tariffs.First(t=>t[0]==s[2]);
        using var f=new ChargeForm();
        f.account.Text=s[0]+" · "+s[1];
        f.tariff.Text=t[1]+" · "+Kinds[int.Parse(t[4])];
        f.volume.Enabled=t[4]!="0";
        f.volume.Value=1;
        void Preview() => f.total.Text=(Billing.Preview(t,(int)Units(f.volume))/100m).ToString("F2")+" ₽";
        f.volume.ValueChanged+=(_,_)=>Preview();
        Preview();
        f.save.Click+=(_,_)=>Run(()=>{
            if(!Confirm($"Списать {f.total.Text} со счёта {s[0]} за {f.month.Value:MM.yyyy}?")) return;
            db.Charge(s[0],Date(f.month),(int)Units(f.volume),t);
            f.DialogResult=DialogResult.OK;
        });
        if(f.ShowDialog(this)==DialogResult.OK) Changed("Начисление проведено.");
    }
    private void Batch() {
        if(!Confirm($"Начислить месячную плату за {batchMonth.Value:MM.yyyy} по всем подходящим счетам?")) return;
        var count=db.Batch(Date(batchMonth));
        Changed($"Начислено по счетам: {count}");
    }
    private void Export() {
        using var dialog=new SaveFileDialog { Filter="CSV (*.csv)|*.csv", FileName="billing.csv" };
        if(dialog.ShowDialog(this)!=DialogResult.OK) return;
        db.Csv(Date(fromDate),Date(toDate),dialog.FileName);
        notice.Text="Сохранено: "+dialog.FileName;
    }
}
