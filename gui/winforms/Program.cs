namespace InternetBilling;
internal static class Program
{
    [STAThread]
    static void Main()
    {
        ApplicationConfiguration.Initialize();
        try
        {
            var dir = Environment.GetEnvironmentVariable("INTERNETBILLING_DATA") ?? Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"InternetBilling");
            Directory.CreateDirectory(dir);
            using var db = new Billing(Path.Combine(dir,"billing.sqlite"));
            Application.Run(new MainForm(db));
        }
        catch (Exception e) { MessageBox.Show(e.Message,"Ошибка запуска",MessageBoxButtons.OK,MessageBoxIcon.Error); }
    }
}
