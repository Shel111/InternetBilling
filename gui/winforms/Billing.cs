using System.Runtime.InteropServices;
using Microsoft.Win32.SafeHandles;
namespace InternetBilling;

// Входные строки маршалируются как UTF-8. Все суммы и объёмы передаются в сотых долях.
internal sealed class Billing : SafeHandleZeroOrMinusOneIsInvalid
{
    private const string Lib = "BillingNative";
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void Receive(int count,IntPtr fields);
    [DllImport(Lib)] private static extern IntPtr billing_open([MarshalAs(UnmanagedType.LPUTF8Str)] string path);
    [DllImport(Lib)] private static extern void billing_close(IntPtr h);
    [DllImport(Lib)] private static extern IntPtr billing_error();
    [DllImport(Lib)] private static extern int billing_rows(Billing h,int table,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string from,[MarshalAs(UnmanagedType.LPUTF8Str)] string to,Receive receive);
    [DllImport(Lib)] private static extern int billing_tariff(Billing h,int id,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string name,int speed,long rate,int kind,int archived);
    [DllImport(Lib)] private static extern int billing_person(Billing h,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string account,[MarshalAs(UnmanagedType.LPUTF8Str)] string name,int tariff,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string phone,[MarshalAs(UnmanagedType.LPUTF8Str)] string address,int edit);
    [DllImport(Lib)] private static extern int billing_pay(Billing h,[MarshalAs(UnmanagedType.LPUTF8Str)] string account,
        long amount,[MarshalAs(UnmanagedType.LPUTF8Str)] string method);
    [DllImport(Lib)] private static extern int billing_charge(Billing h,[MarshalAs(UnmanagedType.LPUTF8Str)] string account,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string date,int volume,int id,[MarshalAs(UnmanagedType.LPUTF8Str)] string plan,long rate,int kind);
    [DllImport(Lib)] private static extern int billing_preview(int kind,long rate,int volume,out long result);
    [DllImport(Lib)] private static extern int billing_batch(Billing h,[MarshalAs(UnmanagedType.LPUTF8Str)] string date,out int count);
    [DllImport(Lib)] private static extern int billing_csv(Billing h,[MarshalAs(UnmanagedType.LPUTF8Str)] string from,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string to,[MarshalAs(UnmanagedType.LPUTF8Str)] string path);

    public Billing(string path) : base(true) {
        SetHandle(billing_open(path));
        if(IsInvalid) Check(-1);
    }
    protected override bool ReleaseHandle() { billing_close(handle); return true; }
    private static void Check(int result) {
        if(result!=0) throw new InvalidOperationException(Marshal.PtrToStringUTF8(billing_error()));
    }
    public List<string[]> Rows(int table,string from="",string to="") {
        var list=new List<string[]>();
        Check(billing_rows(this,table,from,to,(count,ptr)=>{
            var fields=new string[count];
            for(int i=0;i<count;i++) fields[i]=Marshal.PtrToStringUTF8(Marshal.ReadIntPtr(ptr,i*IntPtr.Size)) ?? "";
            list.Add(fields);
        }));
        return list;
    }
    public void Plan(int id,string name,int speed,long rate,int kind,bool archived)
        =>Check(billing_tariff(this,id,name,speed,rate,kind,archived?1:0));
    public void Person(string account,string name,int tariff,string phone,string address,bool edit)
        =>Check(billing_person(this,account,name,tariff,phone,address,edit?1:0));
    public void Pay(string account,long amount,string method)=>Check(billing_pay(this,account,amount,method));
    public void Charge(string account,string date,int amount,string[] t)
        =>Check(billing_charge(this,account,date,amount,int.Parse(t[0]),t[1],long.Parse(t[3]),int.Parse(t[4])));
    public static long Preview(string[] t,int volume) {
        Check(billing_preview(int.Parse(t[4]),long.Parse(t[3]),volume,out var result));
        return result;
    }
    public int Batch(string date) { Check(billing_batch(this,date,out var count)); return count; }
    public void Csv(string from,string to,string path)=>Check(billing_csv(this,from,to,path));
}
