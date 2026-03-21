// LOGIN
async function login(){
  let user = document.getElementById("user").value;
  let pass = document.getElementById("pass").value;

  let r = await fetch('/api/login',{
    method:'POST',
    headers:{'Content-Type':'application/json'},
    body:JSON.stringify({user,pass})
  });

  let j = await r.json();

  if(!j.ok){
    msg.innerText = "Sai tài khoản";
    return;
  }

  localStorage.setItem("user", user);
  localStorage.setItem("role", j.role);

  if(j.role === "admin"){
    location.href = "admin.html";
  }else{
    location.href = "user.html";
  }
}

// REGISTER
async function register(){
  let user = document.getElementById("user").value;
  let pass = document.getElementById("pass").value;

  let r = await fetch('/api/register',{
    method:'POST',
    headers:{'Content-Type':'application/json'},
    body:JSON.stringify({user,pass})
  });

  let j = await r.json();

  msg.innerText = j.ok ? "OK" : "User tồn tại";
}

// UPLOAD
async function upload(){
  let f = document.getElementById("f").files[0];

  let form = new FormData();
  form.append("file", f);

  let r = await fetch('/api/upload',{
    method:'POST',
    body:form
  });

  let j = await r.json();
  alert(j.ok ? "Upload OK" : "Fail");
}

// LOAD FILE
async function loadFiles(){
  let r = await fetch('/api/files');
  let files = await r.json();

  document.getElementById("files").innerHTML =
    files.map(f=>`<div>${f}</div>`).join('');
}

if(document.getElementById("files")){
  loadFiles();
}

// LOGOUT
function logout(){
  localStorage.clear();
  location.href = "index.html";
}